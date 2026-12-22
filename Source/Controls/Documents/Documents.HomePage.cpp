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

import ClaFi.Icons.MessageIcons;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Formats;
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

    void DocumentsHomePageBase::createNewFolder()
    {
        if (m_storageTiles || !storageFolder().canWrite())
        {
            return;
        }
        std::error_code error;
        const std::wstring name = storageFolder().createSubfolder(error);
        finishCreation(m_newFolderButton, L"Could not create a folder in ", name, error);
    }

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
        Control::invalidateStates({ &m_newButton, &m_newFolderButton, &m_exploreButton });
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

    void DocumentsHomePageBase::alignContent(AlignEvent& event, const ScaledPosition position, ScaledSize& size)
    {
        const Control* actions = topPanel().rightBar();
        const float room = size.x - (Control::isNotNullAndVisible(actions) ? actions->scaledWidth() : 0.0f);
        const auto layoutForWidth = [&](const float captionThreshold) {
            const float extraButtonWidth = m_storageTiles ? 0.0f : 150.0f;
            return room < event.scale(captionThreshold + extraButtonWidth)
                ? ButtonLayout::IconOnly
                : ButtonLayout::IconLeft;
        };
        m_propertiesButton.setButtonLayout(layoutForWidth(480.0f));
        m_viewButton.setButtonLayout(layoutForWidth(410.0f));
        m_newFolderButton.setButtonLayout(layoutForWidth(350.0f));
        m_newButton.setButtonLayout(layoutForWidth(285.0f));
        const bool showPickers = room >= event.scale(380.0f);
        m_cutButton.secondaryPart()->setVisible(showPickers);
        m_copyButton.secondaryPart()->setVisible(showPickers);
        m_exploreButton.setVisible(m_storageTiles || room >= event.scale(400.0f));
        m_propertiesButton.setVisible(m_storageTiles || room >= event.scale(440.0f));
        m_dividerAfterNew.setVisible(m_storageTiles || room >= event.scale(340.0f));
        m_dividerAfterDelete.setVisible(m_storageTiles || room >= event.scale(340.0f));
        DocumentsBasePage::alignContent(event, position, size);
    }

    void DocumentsHomePageBase::nestedDrag(DragEvent& event)
    {
        DocumentsBasePage::nestedDrag(event);
        if (m_storageTiles || event.hoveredControlLocked()
            || (m_fileDragEvent.files.empty() && !event.pastThreshold()))
        {
            return;
        }
        const bool start = m_fileDragEvent.files.empty();
        if (start)
        {
            if (const DocumentTile* tile = m_tiles->tileContaining(&event.control()))
                m_fileDragEvent.files = selectedPaths(tile);
            if (m_fileDragEvent.files.empty())
            {
                return;
            }
            m_dragSourceDestroyConnection =
                event.control().onDestroy(this, &DocumentsHomePageBase::resetDrag);
            m_fileDragEvent.local = true;
            m_fileDragEvent.ask = form().rightButtonDown();
            if (!m_fileDragEvent.ask)
            {
                m_dragSourceName = DocumentsBrowserBase::dragSourceName(m_fileDragEvent.files);
            }
            m_fileDragEvent.canMove = true;
            m_fileDragEvent.canCopy = true;

            auto preview = Tooltip::captureDragPreview(event.control(), event.startPos());
            m_fileDragEvent.image = std::move(preview.image);
            m_fileDragEvent.hotspot = preview.hotspot.toInt();
        }
        event.lockHoveredControl();
        if (m_dragCancelled)
        {
            return;
        }
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        m_fileDragEvent.modifiers = event.modifiers();
        if (!form().geometry().contains(event.currentPos()))
        {
            browser.setDropTarget(nullptr);
            m_dragStamp = event.stamp();
            m_systemDragTimer.postIfIdle();
            return;
        }
        m_systemDragTimer.stop();
        m_dropFolder = browser.dropFolder(form().controlUnderPointer(), m_fileDragEvent, false);
        if (start || Tooltip::control() != this)
        {
            form().tooltip().showDragPreview(*this, m_fileDragEvent.image,
                m_fileDragEvent.hotspot.toFloat());
        }
        else
        {
            form().tooltip().showRightNow(*this);
        }
        Platform::setCursor(CursorShape::Arrow);
    }

    void DocumentsHomePageBase::nestedPressDown(PressDownEvent& event)
    {
        if (!m_fileDragEvent.files.empty())
        {
            m_dragSourceDestroyConnection = {};
            resetDrag();
        }
        DocumentsBasePage::nestedPressDown(event);
    }

    void DocumentsHomePageBase::nestedPressUp(PressUpEvent& event)
    {
        DocumentsBasePage::nestedPressUp(event);
        if (m_fileDragEvent.files.empty())
        {
            return;
        }
        m_dragSourceDestroyConnection = {};
        event.handled.preventClick = true;
        event.scrollIntoView = false;
        if (Tooltip::control() == this)
        {
            Tooltip::stopAndHide();
        }
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        if (m_dragCancelled)
        {
            resetDrag();
            return;
        }
        m_fileDragEvent.modifiers = event.modifiers;
        m_dropFolder = browser.dropFolder(form().controlUnderPointer(), m_fileDragEvent, false);
        m_systemDragTimer.stop();
        browser.m_dropTargetExpandTimer.stop();
        if (m_dropFolder.empty())
        {
            resetDrag();
            return;
        }
        // The folder refresh can destroy the control that is handling the release.
        m_dropTimer.post();
    }

    void DocumentsHomePageBase::nestedKeyDown(KeyDownEvent& event)
    {
        if (!m_fileDragEvent.files.empty() && event.key == Keys::Escape)
        {
            m_dragCancelled = true;
            m_systemDragTimer.stop();
            documentsBrowserOf(*this).setDropTarget(nullptr);
            if (Tooltip::control() == this)
            {
                Tooltip::stopAndHide();
            }
            event.handled = true;
            return;
        }
        DocumentsBasePage::nestedKeyDown(event);
    }

    void DocumentsHomePageBase::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_fileDragEvent.files.empty() || m_dragCancelled
            || (!Input::isMouseDown() && !form().rightButtonDown()))
        {
            DocumentsBasePage::nestedAdjustTooltip(event);
            return;
        }
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        event.text = browser.dropHint(m_fileDragEvent, m_dragSourceName, m_dropFolder);
        event.placeDragHint(form().mousePos());
    }

    // **The tile the user is on**, which a right click has just moved the current item to, so the
    // browser's Open and Open in new tab are about the tile the menu was raised from as well as
    // about the one the keyboard stands on.
    std::wstring DocumentsHomePageBase::pathToOpen()
    {
        return tilePagePath(m_tiles->currentFileName());
    }

    IDocumentTiles& DocumentsHomePageBase::documentTiles()
    {
        if (!m_tiles)
            noReach("The document tiles have not been connected");
        return *m_tiles;
    }

    void DocumentsHomePageBase::connectTiles(IDocumentTiles& tiles)
    {
        m_tiles = &tiles;
        if (!m_storageTiles)
        {
            body()->onContextPopup([this](ContextPopupEvent& event) {
                event.stopPropagation();
                Menu menu{ *event.control };
                menu.add(StdActions::paste);
                if (storageFolder().canWrite())
                {
                    menu.add(L"New folder", makeOnEvent<ClickEvent>(this, &DocumentsHomePageBase::createNewFolder));
                }
                menu.add(L"Refresh", MenuItem::OnClick{ [this](ClickEvent&) {
                    storageFolder().refresh();
                } });
                menu.execute();
            });
        }
        documentsRebuilt();
        StackView& view = tiles.view();
        tiles.onListViewModeChange([this](DocumentListViewModeChangeEvent& event) {
            const DocumentListViewMode mode = event.sender().listViewMode();
            DocumentsBrowserBase& browser = documentsBrowserOf(*this);
            m_viewButton.invalidate();
            browser.saveListViewMode(m_storageTiles != nullptr, mode);
        });
        m_viewButton.onDrawIcon([this](DrawIconEvent& event) {
            drawListViewIcon(event, m_tiles->listViewMode());
        });
        m_viewButton.onDropdown(this, &DocumentsHomePageBase::showViewMenu);
        m_deleteButton.onAdjustTooltip([this](AdjustTooltipEvent& event) {
            event.text = m_storageTiles ? Text{ L"Remove the selected storage" }
                : Text{ L"Move the selection ", k_trashDestination };
        });

        // Answered by the page, not by the button: the toolbar button, the Delete key and a menu
        // item carrying the same action all land here, and the selection they act on is this
        // page's.
        bindAction(*this, StdActions::del, [this] { return canDeleteSelectedFiles(); },
            [this](ActionClickEvent& event) {
                deleteSelectedFiles(event.presenter ? *event.presenter : m_deleteButton);
            });
        const auto query = [this](GetActionStateEvent& event) {
            if (!m_storageTiles)
            {
                const bool available = storageFolder().available()
                    && (m_tiles->currentTile() || !m_tiles->view().selection().empty());
                event.claim({ .enabled = available && (&event.action == &StdActions::copy
                    || canMoveSelection()) });
            }
        };
        const auto copyFiles = [this](ActionClickEvent& event) {
            if (!m_storageTiles)
            {
                DocumentsBrowserBase& browser = documentsBrowserOf(*this);
                browser.setFileClipboard(selectedPaths(), &event.action == &StdActions::cut, event.stamp);
            }
        };
        bindAction(*this, StdActions::cut, query, copyFiles);
        bindAction(*this, StdActions::copy, query, copyFiles);
        bindAction(*this, StdActions::paste, [this](GetActionStateEvent& event) {
            if (!m_storageTiles)
            {
                event.claim({ .enabled = storageFolder().canWrite()
                    && formContext().clipboard().findFormatMatch(
                        { Transfer::FileList::format() }).has_value() });
            }
        }, [this](ActionClickEvent& event) {
            if (!m_storageTiles)
            {
                DocumentsBrowserBase& browser = documentsBrowserOf(*this);
                browser.pasteFiles(m_pasteButton, storageFolder().directory(), event.stamp);
            }
        });

        m_selectionChangeConnection = view.onSelectionChange([](StackView::SelectionChangeEvent&) {
            Action::invalidateAll({ StdActions::copy, StdActions::cut, StdActions::del });
        });
        m_currentItemChangeConnection = view.onCurrentItemChange([this](CurrentItemChangeEvent&) {
            Control::invalidateStates({ &m_propertiesButton, &m_exploreButton });
            Action::invalidateAll({ StdActions::del, StdActions::copy, StdActions::cut });
        });
        tiles.onDocumentsRebuilt(this, &DocumentsHomePageBase::documentsRebuilt);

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
            if (const DocumentTile* tile = m_tiles->tileContaining(&event.clickedControl))
            {
                event.stopPropagation();
                openTileInNewTab(*tile);
            }
        });
    }

    DocumentListViewMode DocumentsHomePageBase::savedListViewMode() const
    {
        const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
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
        refreshCutItems();
        for (DocumentTile* tile : m_tiles->tiles())
            identifyHistoryControl(*tile, std::wstring{ tile->fileName() });
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        if (!browser.m_pendingTransferSelection.empty()
            && browser.m_pendingTransferSelection.front().parent_path()
                == storageFolder().directory())
        {
            selectFiles(browser.m_pendingTransferSelection);
            browser.m_pendingTransferSelection.clear();
        }
        if (!m_pendingRenameFileName.empty())
            scheduleRenameAfterLayout(m_pendingRenameFileName);
    }

    std::wstring DocumentsHomePageBase::tilePagePath(const std::wstring_view fileName) const
    {
        if (m_storageTiles || primaryStorage())
        {
            return pagePathOfDocument(fileName);
        }
        const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        return browser.documentPath(storageFolder(), fileName);
    }

    const DocumentTile* DocumentsHomePageBase::currentTileIfAvailable() const
    {
        const DocumentTile* tile = m_tiles ? m_tiles->currentTile() : nullptr;
        return tile && tile->folder().available() ? tile : nullptr;
    }

    DocumentsFolder* DocumentsHomePageBase::selectedStorage() const
    {
        const DocumentTile* tile = currentTileIfAvailable();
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
                menu.markCurrent(item, MenuSelection::FocusedIndicator);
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
            if (const DocumentTile* tile = currentTileIfAvailable(); selectedFiles.empty() && tile)
            {
                selectedFiles.push_back(tile->path());
            }
        }
        Platform::openFolder(&form(), storage->directory(), selectedFiles);
    }

    void DocumentsHomePageBase::editStorage(DocumentsFolder* storage)
    {
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        Control& button = storage ? m_propertiesButton : static_cast<Control&>(m_newButton);
        browser.editStorage(button, storage);
    }

    void DocumentsHomePageBase::showProperties()
    {
        const DocumentTile* tile = currentTileIfAvailable();
        if (!tile)
        {
            return;
        }
        if (DocumentsFolder* storage = tile->storage())
        {
            editStorage(storage);
            return;
        }
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        if (tile->isSubfolder())
        {
            browser.showFolderProperties(m_propertiesButton, tile->folder(), tile->path());
            return;
        }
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
                const auto& tile = static_cast<const DocumentTile&>(*item);
                const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
                return tile.isSubfolder() ? browser.canChangeFolder(storageFolder(), tile.path())
                    : storageFolder().canWriteFile(tile.path());
            });
    }

    // **Asked for on a tick**, because the rebuild that created the tile is still on the stack: it
    // holds the list this tile is in, and clears it, and the editor runs a message loop of its
    // own. The tile has no layout yet either, so the editor waits for the form to settle by
    // itself - see WithInPlaceEdit::openEditor.
    void DocumentsHomePageBase::scheduleRenameAfterLayout(const std::wstring_view fileName)
    {
        m_pendingRenameFileName = fileName;
        m_renameTimer.post();
    }

    void DocumentsHomePageBase::openPendingRenameEditor()
    {
        // Found again rather than kept as a pointer: another rebuild may have run in between and
        // taken the tile with it.
        DocumentTile* tile = m_tiles->tileByFileName(m_pendingRenameFileName);
        m_pendingRenameFileName.clear();
        if (!tile)
            return;
        // **The focus**, not just the current item: the focus is still on the button that made the
        // document, which is where it would go back to when the editor closes.
        if (tile->trySetFocus())
        {
            tile->openEditor();
        }
    }

    void DocumentsHomePageBase::acceptTileEdit(DocumentTile& tile, AcceptEditEvent& event)
    {
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        Browser::PageData* data = browser.findOrCreatePageData(tilePagePath(tile.fileName()));
        if (!data || tile.isSubfolder() != browser.isFolderPage(*data))
        {
            event.refuse(L"This item is unavailable.");
            return;
        }
        const std::wstring newName = browser.renamePage(*data, event);
        if (newName.empty())
        {
            return;
        }
        browser.renamePageData(*data, newName);
        // **The file is renamed and this tile still says otherwise** until the folder reports, and
        // the watch behind that waits out a quiet period first. The rebuild replaces this tile
        // with one that reads the same.
        // A new name can wrap to a different height in the tile's fixed width.
        tile.setPlainDisplayText(event.text.plainText(), InvalidationScope::Layout);
        // **A rename moves the tile the list remembers.** The file name is the whole of a tile's
        // identity here, so the one to come back to after the rebuild is under the new name.
        m_tiles->selectFileNameAfterRebuild(newName);
    }

    void DocumentsHomePageBase::showTileMenu(DocumentTile& tile, ContextPopupEvent& event)
    {
        Menu menu{ tile };
        if (!tile.storage())
        {
            menu.addToCommandBar(StdActions::cut);
            menu.addToCommandBar(StdActions::copy);
            menu.addToCommandBar(StdActions::paste);
            menu.addToCommandBar(StdActions::rename);
        }
        menu.addToCommandBar(StdActions::del);
        menu.add(Browser::Actions::Open);
        menu.add(Browser::Actions::OpenInNewTab);
        FilePaths files;
        std::optional<DocumentTransfer> transfer;
        if (!tile.storage())
        {
            files = selectedPaths(&tile);
            menu.addSeparator();
            menu.add(L"Copy to folder...", MenuItem::OnClick{ [&transfer](ClickEvent&) {
                transfer = DocumentTransfer::Copy;
            } });
            if (canMoveSelection())
            {
                menu.add(L"Move to folder...", MenuItem::OnClick{ [&transfer](ClickEvent&) {
                    transfer = DocumentTransfer::Move;
                } });
            }
        }
        menu.addSeparator();
        menu.add(L"Properties", makeOnEvent<ClickEvent>(this, &DocumentsHomePageBase::showProperties));
        // The tile has answered, so nothing above it raises a second menu behind this one. Said
        // before the menu runs, because a command is free to take this tile down with it.
        event.stopPropagation();
        menu.execute();
        if (transfer)
        {
            transferFiles(files, *transfer);
        }
    }

    void DocumentsHomePageBase::beginSystemFileDrag()
    {
        if (m_dragCancelled || m_fileDragEvent.files.empty()
            || (!Input::isMouseDown() && !form().rightButtonDown()))
        {
            return;
        }
        const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        FileDragEvent drag = std::exchange(m_fileDragEvent, {});
        const InputStamp stamp = m_dragStamp;
        drag.canMove = std::ranges::all_of(drag.files, [&](const std::filesystem::path& path) {
            return browser.canMoveFrom(path) && !browser.hasOpenTabAtOrBelow(path);
        });
        FormBase& owner = form();
        // The tile can consume the release before the page receives it.
        m_dragSourceDestroyConnection = {};
        resetDrag();
        // The system can consume the real release or deliver it to another window.
        if (drag.ask)
        {
            owner.wnd_rightButton(owner.mousePos(), stamp, false);
        }
        else
        {
            owner.wnd_mouseUp(owner.mousePos());
        }
        owner.window().beginFileDrag(drag, stamp);
    }

    void DocumentsHomePageBase::resetDrag()
    {
        if (Tooltip::control() == this)
        {
            Tooltip::stopAndHide();
        }
        documentsBrowserOf(*this).setDropTarget(nullptr);
        m_systemDragTimer.stop();
        m_fileDragEvent = {};
        m_dropFolder.clear();
        m_dragCancelled = false;
        m_dropTimer.stop();
    }

    void DocumentsHomePageBase::completeLocalDrop()
    {
        FileDragEvent drag = std::exchange(m_fileDragEvent, {});
        const std::filesystem::path destination = std::exchange(m_dropFolder, {});
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        browser.finishDrop(drag, destination);
    }

    void DocumentsHomePageBase::selectFiles(const FilePaths& paths)
    {
        std::vector<Control*> selection;
        for (const std::filesystem::path& path : paths)
        {
            if (DocumentTile* tile = m_tiles->tileByFileName(path.filename().wstring()))
            {
                selection.push_back(tile);
            }
        }
        if (!selection.empty())
        {
            m_tiles->view().setCurrentItem(*selection.front());
            m_tiles->view().setSelection(selection);
        }
    }

    bool DocumentsHomePageBase::canMoveSelection() const
    {
        if (m_storageTiles || !storageFolder().canWrite())
        {
            return false;
        }
        const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        const auto movable = [&](const DocumentTile& tile) {
            return !tile.isSubfolder() || browser.canChangeFolder(storageFolder(), tile.path());
        };
        const auto& selection = m_tiles->view().selection();
        if (selection.empty())
        {
            const DocumentTile* tile = currentTileIfAvailable();
            return tile && movable(*tile);
        }
        return std::ranges::all_of(selection, [&](const Control* item) {
            return movable(static_cast<const DocumentTile&>(*item));
        });
    }

    void DocumentsHomePageBase::refreshCutItems()
    {
        if (!m_storageTiles && m_tiles)
        {
            const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
            for (DocumentTile* tile : m_tiles->tiles())
            {
                tile->setCut(std::ranges::find(browser.m_cutFiles, tile->path()) != browser.m_cutFiles.end());
            }
        }
    }

    FilePaths DocumentsHomePageBase::selectedPaths(const DocumentTile* pressed) const
    {
        const auto& selection = m_tiles->view().selection();
        if (pressed && !selection.contains(pressed))
        {
            return { pressed->path() };
        }
        FilePaths files;
        for (const DocumentTile* tile : m_tiles->tiles())
        {
            if (selection.contains(tile))
            {
                files.push_back(tile->path());
            }
        }
        if (files.empty() && currentTileIfAvailable())
        {
            files.push_back(currentTileIfAvailable()->path());
        }
        return files;
    }

    void DocumentsHomePageBase::transferFiles(const FilePaths& files, const DocumentTransfer transfer)
    {
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        Control& button = transfer == DocumentTransfer::Copy ? m_copyButton : m_cutButton;
        const std::filesystem::path path = browser.chooseDestination(button, storageFolder(), transfer);
        if (!path.empty())
        {
            static_cast<void>(browser.transferItems(button, files, path, transfer));
        }
    }

    // **Open is the command, and the browser answers it**, on a wait rather than from inside the
    // press that asked. The tile is the presenter: it is where the command was given.
    void DocumentsHomePageBase::openDocument(Control& presenter, const InputStamp stamp)
    {
        Browser::Actions::Open.invoke(form(), &presenter, stamp);
    }

    void DocumentsHomePageBase::openTileInNewTab(const DocumentTile& tile)
    {
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        const std::wstring path = tilePagePath(tile.fileName());
        if (path.empty())
        {
            return;
        }
        if (Browser::PageData* page = browser.findOrCreatePageData(path))
        {
            browser.addTab(*page, {}, Browser::SelectTab::No);
        }
    }

    void DocumentsHomePageBase::createNewFile(const DocumentTemplate* documentTemplate)
    {
        std::error_code error;
        const std::wstring fileName = storageFolder().createFile(documentTemplate, error);
        finishCreation(m_newButton, L"Could not create the document in ", fileName, error);
    }

    void DocumentsHomePageBase::finishCreation(Control& initiator, const std::wstring_view operation,
        const std::wstring& name, const std::error_code& error)
    {
        // The folder may have been created even if the command failed.
        m_exploreButton.invalidateState();
        if (name.empty())
        {
            ContextMessage::show(initiator, Icons::fileErrorText(operation,
                appContext().fileLink(storageFolder().directory()), error));
            return;
        }

        // Wait for the new tile before opening its editor.
        m_tiles->selectFileNameAfterRebuild(name);
        m_pendingRenameFileName = name;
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
                DocumentsBrowserBase& browser = documentsBrowserOf(*this);
                browser.removeStorage(initiator, *storage);
            }
            return;
        }
        if (!canDeleteSelectedFiles())
        {
            return;
        }

        // A watch can rebuild the list while the question is open. Delete only the entries
        // the user was asked about, even if the new list selected something else.
        struct SelectedItem
        {
            std::filesystem::path path;
            bool folder;
        };
        std::vector<SelectedItem> selection;
        for (const Control* item : m_tiles->view().selection())
        {
            const auto& tile = static_cast<const DocumentTile&>(*item);
            selection.push_back({ tile.path(), tile.isSubfolder() });
        }
        const std::wstring next = fileNameToSelectAfterDeletion();
        if (!confirmDeleting(initiator))
        {
            return;
        }
        m_tiles->selectFileNameAfterRebuild(next);
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        Text failures;
        for (const auto& [file, folder] : selection)
        {
            std::error_code error;
            std::wstring nativeMessage;
            const bool removed = folder ? browser.deleteSubfolder(storageFolder(), file, error, nativeMessage)
                : storageFolder().deleteFile(file, error, &nativeMessage);
            if (!removed)
            {
                if (!failures.empty())
                {
                    failures << k_endLine;
                }
                failures << trashErrorText(L"Could not move ", appContext().fileLink(file), error, nativeMessage);
            }
        }
        if (!failures.empty())
        {
            ContextMessage::show(initiator, std::move(failures));
        }
    }

    std::wstring DocumentsHomePageBase::fileNameToSelectAfterDeletion()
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
        const DocumentTile* selectedFolder{};
        int selectedCount = 0;
        int editedCount = 0;
        for (Control* item : m_tiles->view().selection())
        {
            const DocumentTile* tile = static_cast<const DocumentTile*>(item);
            ++selectedCount;
            if (tile->isSubfolder())
            {
                selectedFolder = tile;
                continue;
            }
            if (!folder().isEdited(tile->path()))
                continue;
            soleEdited = editedCount == 0 ? tile : nullptr;
            ++editedCount;
        }

        if (selectedFolder)
        {
            Text message{ L"Move " };
            if (selectedCount == 1)
            {
                message << appContext().fileLink(selectedFolder->path());
            }
            else
            {
                message << selectedCount << L" selected items";
            }
            message << L" " << k_trashDestination << L"?" << k_endLine
                << L"This includes all folder contents, even files this app does not show.";
            MessageDialog dialog{ initiator, L"Delete selection", message, MessageIcon::Warning };
            return dialog.executeYesNo(DialogAnswer::No) == DialogAnswer::Yes;
        }

        if (editedCount == 0)
        {
            return true;
        }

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
                .append(kind.pluralName);
            message << documentInQuestionText(subject)
                << L" of " << selectedCount << L" have been edited.";
        }
        message << k_endLine << L"Move ";
        if (selectedCount == 1)
        {
            message << L"it";
        }
        else
        {
            message << selectedCount << L" selected items";
        }
        message << L" " << k_trashDestination << L"?";

        MessageDialog dialog{
            initiator,
            std::wstring{ L"Delete " }.append(selectedCount == 1
                ? kind.singularName : kind.pluralName),
            message,
            Icons::DeleteIcon::drawDocumentDelete
        };
        return dialog.executeYesNo(DialogAnswer::No) == DialogAnswer::Yes;
    }
}
