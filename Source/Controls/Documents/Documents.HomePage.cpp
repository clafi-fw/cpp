module ClaFi.Documents.HomePage;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.List;
import ClaFi.Documents.Utils;

import ClaFi.Browser.Actions;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;

import ClaFi.Icons.CopyIcon;
import ClaFi.Icons.DeleteIcon;
import ClaFi.Icons.ErrorIcon;
import ClaFi.Icons.PasteIcon;
import ClaFi.Icons.RowIcons;

import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Menu;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.StackView;

import ClaFi.StdActions;

import ClaFi.Core.Graphics.Canvas;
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
        const std::wstring name = storageFolder().createFolder(error);
        m_exploreButton.invalidateState();
        if (name.empty())
        {
            Text message{ L"Could not create a folder in ", appContext().fileLink(storageFolder().directory()), L"." };
            if (error)
            {
                message << L" " << errorDescription(error);
            }
            ContextMessage::show(m_newFolderButton, std::move(message));
            return;
        }
        m_tiles->selectFileNameAfterRebuild(name);
        m_fileNameToRename = name;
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
        m_newButton.invalidateState();
        m_newFolderButton.invalidateState();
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

    void DocumentsHomePageBase::alignContent(AlignEvent& event, const ScaledPosition position, ScaledSize& size)
    {
        const Control* actions = topPanel().rightBar();
        const float room = size.x - (actions && actions->visible() ? actions->scaledWidth() : 0.0f);
        const auto mode = [&](const float width) {
            const float buttons = m_storageTiles ? 0.0f : 150.0f;
            return room < event.scale(width + buttons) ? ButtonViewMode::IconOnly : ButtonViewMode::LeftIcon;
        };
        m_propertiesButton.setViewMode(mode(480.0f));
        m_viewButton.setViewMode(mode(410.0f));
        m_newFolderButton.setViewMode(mode(350.0f));
        m_newButton.setViewMode(mode(285.0f));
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
        if (m_storageTiles || event.hoveredControlLocked() || (m_drag.files.empty() && !event.pastThreshold()))
        {
            return;
        }
        const bool start = m_drag.files.empty();
        if (start)
        {
            for (const DocumentTile* tile : m_tiles->tiles())
            {
                if (tile->containsNested(event.control()))
                {
                    m_drag.files = selectedPaths(tile);
                    break;
                }
            }
            if (m_drag.files.empty())
            {
                return;
            }
            m_dragSourceGone = event.control().onDestroy([this](DestroyEvent&) {
                if (Tooltip::control() == this)
                {
                    Tooltip::stopAndHide();
                }
                resetDrag();
            });
            m_drag.local = true;
            m_drag.ask = form().rightButtonDown();
            if (!m_drag.ask)
            {
                m_dragSourceName = DocumentsBrowserBase::dragSourceName(m_drag.files);
            }
            m_drag.canMove = true;
            m_drag.canCopy = true;
        }
        event.lockHoveredControl();
        if (m_dragCancelled)
        {
            return;
        }
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        if (!form().geometry().contains(event.currentPos()))
        {
            browser.setDropTarget(nullptr);
            m_dragStamp = event.stamp();
            if (!m_handoffTimer.isActive())
            {
                m_handoffTimer.start(MilliSeconds{ 0u });
            }
            return;
        }
        m_handoffTimer.stop();
        m_drag.modifiers = Platform::keyModifiers();
        m_dropFolder = browser.dropFolder(form().controlUnderPointer(), m_drag, false);
        if (start)
        {
            const Graphics::IBackend* backend = form().context().canvas().backend();
            IntRect rect = event.control().visibleRectInForm().rounded();
            Graphics::Bitmap snapshot;
            if (backend && rect.intersectWith(IntRect::FromDimensions({}, backend->size())))
            {
                snapshot = backend->capturePixels(rect);
            }
            form().tooltip().showDragPreview(*this, std::move(snapshot),
                event.startPos() - rect.toFloat().topLeft());
        }
        else
        {
            form().tooltip().showRightNow(*this);
        }
        Platform::setCursor(CursorShape::Arrow);
    }

    void DocumentsHomePageBase::nestedPressDown(PressDownEvent& event)
    {
        if (!m_drag.files.empty())
        {
            m_dragSourceGone = {};
            resetDrag();
        }
        DocumentsBasePage::nestedPressDown(event);
    }

    void DocumentsHomePageBase::nestedPressUp(PressUpEvent& event)
    {
        DocumentsBasePage::nestedPressUp(event);
        if (m_drag.files.empty())
        {
            return;
        }
        m_dragSourceGone = {};
        event.handled.preventClick = true;
        event.scrollIntoView = false;
        if (Tooltip::control() == this)
        {
            Tooltip::stopAndHide();
        }
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        if (m_dragCancelled)
        {
            resetDrag();
            return;
        }
        m_drag.modifiers = event.modifiers;
        m_dropFolder = browser.dropFolder(form().controlUnderPointer(), m_drag, false);
        m_handoffTimer.stop();
        browser.m_expandTimer.stop();
        if (m_dropFolder.empty())
        {
            resetDrag();
            return;
        }
        // The folder refresh can destroy the control that is handling the release.
        m_dropTimer.start(MilliSeconds{ 0u });
    }

    void DocumentsHomePageBase::nestedKeyDown(KeyDownEvent& event)
    {
        if (!m_drag.files.empty() && event.key == Keys::Escape)
        {
            m_dragCancelled = true;
            m_handoffTimer.stop();
            static_cast<DocumentsBrowserBase&>(tab().browserControl()).setDropTarget(nullptr);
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
        if (m_drag.files.empty() || m_dragCancelled || (!Input::isMouseDown() && !form().rightButtonDown()))
        {
            DocumentsBasePage::nestedAdjustTooltip(event);
            return;
        }
        if (m_dropFolder.empty())
        {
            event.text = Text{ InTextIcon{ Icons::RowIcons::Size, Icons::ErrorIcon::draw } };
        }
        else
        {
            const bool move = m_drag.action == FileDropAction::Move;
            const auto icon = m_drag.ask ? Icons::PasteIcon::draw
                : move ? Icons::RowIcons::drawMoveInto : Icons::CopyIcon::draw;
            event.text = Text{ InTextIcon{ Icons::RowIcons::Size, icon }, Space{ Icons::RowIcons::Gap } };
            if (m_drag.ask)
            {
                event.text << L"Paste options in ";
            }
            else
            {
                event.text << (move ? L"Move " : L"Copy ") << m_dragSourceName << L" to ";
            }
            const auto& browser = static_cast<const DocumentsBrowserBase&>(tab().browserControl());
            event.text << appContext().fileLink(m_dropFolder, browser.dropTargetName(m_dropFolder));
        }
        event.placement = FormPlacement::Mouse;
        event.anchorRect = FloatRect::FromDimensions(form().mousePos(), {});
        event.hideOnUserInput = false;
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
        if (!m_storageTiles)
        {
            body()->onContextPopup([this](ContextPopupEvent& event) {
                event.stopPropagation();
                Menu menu{ *event.control };
                menu.add(StdActions::paste);
                if (storageFolder().canWrite())
                {
                    menu.add(L"New folder", MenuItem::OnClick{ [this](ClickEvent&) {
                        createNewFolder();
                    } });
                }
                menu.add(L"Refresh", MenuItem::OnClick{ [this](ClickEvent&) {
                    storageFolder().refresh();
                } });
                menu.execute();
            });
        }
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
            {
                event.claim({ .enabled = canDeleteSelectedFiles() });
            }
            else if (!m_storageTiles && (&event.action == &StdActions::cut || &event.action == &StdActions::copy))
            {
                const bool available = storageFolder().available()
                    && (m_tiles->currentTile() || !m_tiles->view().selection().empty());
                event.claim({ .enabled = available && (&event.action == &StdActions::copy
                    || canMoveSelection()) });
            }
            else if (!m_storageTiles && &event.action == &StdActions::paste)
            {
                event.claim({ .enabled = storageFolder().canWrite()
                    && formContext().clipboard().accepts({ Transfer::FileList::format() }).has_value() });
            }
        });
        onActionClick([this](ActionClickEvent& event) {
            // Under whatever presented the command, so a question about it stands where the user
            // is looking. The Delete key presents nothing, and the toolbar button is where the
            // command lives on this page.
            if (&event.action == &StdActions::del)
            {
                deleteSelectedFiles(event.presenter ? *event.presenter : m_deleteButton);
            }
            else if (!m_storageTiles && (&event.action == &StdActions::cut || &event.action == &StdActions::copy))
            {
                auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
                browser.setFileClipboard(selectedPaths(), &event.action == &StdActions::cut, event.stamp);
            }
            else if (!m_storageTiles && &event.action == &StdActions::paste)
            {
                auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
                browser.pasteFiles(m_pasteButton, storageFolder().directory(), event.stamp);
            }
        });

        m_selectionChanged = view.onSelectionChange([](SelectionChangeEvent&) {
            StdActions::copy.invalidateState();
            StdActions::cut.invalidateState();
            StdActions::del.invalidateState();
        });
        m_currentItemChanged = view.onCurrentItemChange([this](CurrentItemChangeEvent&) {
            m_propertiesButton.invalidateState();
            m_exploreButton.invalidateState();
            StdActions::del.invalidateState();
            StdActions::copy.invalidateState();
            StdActions::cut.invalidateState();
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
        refreshCutItems();
        for (DocumentTile* tile : m_tiles->tiles())
            identifyHistoryControl(*tile, std::wstring{ tile->fileName() });
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        if (!browser.m_transferSelection.empty()
            && browser.m_transferSelection.front().parent_path() == storageFolder().directory())
        {
            selectFiles(browser.m_transferSelection);
            browser.m_transferSelection.clear();
        }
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
                const auto& browser = static_cast<const DocumentsBrowserBase&>(browserControl());
                return tile.isSubfolder() ? browser.canChangeFolder(storageFolder(), tile.path())
                    : storageFolder().canWriteFile(tile.path());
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
        if (tile->trySetFocus())
        {
            tile->openEditor();
        }
    }

    void DocumentsHomePageBase::acceptTileEdit(DocumentTile& tile, AcceptEditEvent& event)
    {
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        Browser::PageData* data = browser.findPageData(tilePagePath(tile.fileName()));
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
        tile.text().clear();
        tile.text() << event.text.plainText();
        // A name is as many lines as it needs inside a fixed width, so a new one is a new height.
        tile.invalidateFormAlign();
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
        menu.add(L"Properties", MenuItem::OnClick{ [this](ClickEvent&) {
            showProperties();
        } });
        // The tile has answered, so nothing above it raises a second menu behind this one. Said
        // before the menu runs, because a command is free to take this tile down with it.
        event.stopPropagation();
        menu.execute();
        if (transfer)
        {
            transferFiles(files, *transfer);
        }
    }

    void DocumentsHomePageBase::handOffDrag()
    {
        if (m_dragCancelled || m_drag.files.empty() || (!Input::isMouseDown() && !form().rightButtonDown()))
        {
            return;
        }
        const auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        FileDragEvent drag = m_drag;
        const InputStamp stamp = m_dragStamp;
        drag.canMove = std::ranges::all_of(drag.files, [&](const std::filesystem::path& path) {
            return browser.canMoveFrom(path) && !browser.openAt(path);
        });
        FormBase& owner = form();
        m_dragCancelled = true;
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
        static_cast<DocumentsBrowserBase&>(tab().browserControl()).setDropTarget(nullptr);
        m_handoffTimer.stop();
        m_drag = {};
        m_dropFolder.clear();
        m_dragCancelled = false;
        m_dropTimer.stop();
    }

    void DocumentsHomePageBase::finishDrop()
    {
        FileDragEvent drag = std::exchange(m_drag, {});
        const std::filesystem::path destination = std::exchange(m_dropFolder, {});
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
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
            selection.front()->scrollIntoViewOnAlign();
        }
    }

    bool DocumentsHomePageBase::canMoveSelection() const
    {
        if (m_storageTiles || !storageFolder().canWrite())
        {
            return false;
        }
        const auto& browser = static_cast<const DocumentsBrowserBase&>(browserControl());
        const auto movable = [&](const DocumentTile& tile) {
            return !tile.isSubfolder() || browser.canChangeFolder(storageFolder(), tile.path());
        };
        const auto& selection = m_tiles->view().selection();
        if (selection.empty())
        {
            const DocumentTile* tile = availableTile();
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
            const auto& browser = static_cast<const DocumentsBrowserBase&>(browserControl());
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
        if (files.empty() && availableTile())
        {
            files.push_back(availableTile()->path());
        }
        return files;
    }

    void DocumentsHomePageBase::transferFiles(const FilePaths& files, const DocumentTransfer transfer)
    {
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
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
        const std::wstring next = fileNameAfterDeleting();
        if (!confirmDeleting(initiator))
        {
            return;
        }
        m_tiles->selectFileNameAfterRebuild(next);
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        Text failures;
        for (const auto& [file, folder] : selection)
        {
            std::error_code error;
            const bool removed = folder ? browser.deleteSubfolder(storageFolder(), file, error)
                : storageFolder().deleteFile(file, error);
            if (!removed)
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
            Text message{ L"Permanently delete " };
            if (selectedCount == 1)
            {
                message << appContext().fileLink(selectedFolder->path());
            }
            else
            {
                message << selectedCount << L" selected items";
            }
            message << L" and all folder contents, including files this app does not show?";
            MessageDialog dialog{ initiator, L"Delete folder contents", message, MessageIcon::Warning };
            dialog.add(DialogAnswer::Yes);
            dialog.add(DialogAnswer::No).makeCurrentItem();
            return dialog.execute() == DialogAnswer::Yes;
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
