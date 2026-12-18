module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Documents.HomePage;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Folder;
import ClaFi.Documents.List;

import ClaFi.Browser.Control;

import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;

import ClaFi.Icons.OpenInExplorerIcon;
import ClaFi.Icons.PlusMark;
import ClaFi.Icons.PropertiesIcon;

import ClaFi.StdActions;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    export template<typename T>
        concept IsDocumentTiles = std::derived_from<T, IDocumentTiles>;

    // The commands over the folder's documents, worked over the tiles connected. See Documents
    export class DocumentsHomePageBase : public DocumentsBasePage
    {
        friend class DocumentsBrowserBase;
    public:
        template<typename... Args>
        explicit DocumentsHomePageBase(const CreateParams&, Args&&...);
    public:
        void createNewFolder();
        void restoreListViewMode();
        void selectItemByPagePath(std::wstring_view);
        void rebuildStorageTiles(std::wstring_view selection);
    protected:
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        [[nodiscard]] bool draggingItems() const { return !m_drag.files.empty(); }
        void nestedDrag(DragEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        std::wstring pathToOpen() override;
        // Works the page over these tiles from here on. Called once, by the page that built them.
        void connectTiles(IDocumentTiles&);
        [[nodiscard]] DocumentListViewMode savedListViewMode() const;
        // The handlers for tile renames and context menus.
        [[nodiscard]] DocumentEditHandler editHandler();
        [[nodiscard]] DocumentMenuHandler menuHandler();
        [[nodiscard]] const StorageTiles* storageTiles() const { return m_storageTiles; }
        // What the page owes tiles that have just been built afresh: the tile a new document is
        // waiting to be named on. A derived page adds what it owes, after this.
        virtual void documentsRebuilt();
    private:
        class ToolbarMenuButton : public SplitButton
        {
        public:
            using SplitButton::SplitButton;
        protected:
            [[nodiscard]] bool dropOnPrimaryPress() const override { return true; }
        };
    private:
        [[nodiscard]] std::wstring tilePagePath(std::wstring_view fileName) const;
        [[nodiscard]] const DocumentTile* availableTile() const;
        [[nodiscard]] DocumentsFolder* selectedStorage() const;
        [[nodiscard]] DocumentsFolder* folderToExplore() const;
        void showViewMenu();
        void openFolder();
        void editStorage(DocumentsFolder*);
        void showProperties();
        [[nodiscard]] bool canDeleteSelectedFiles() const;
        // Asks for the tile under `fileName` to be renamed once the pass that lays it out has run.
        void renameAfterAlign(std::wstring_view fileName);
        void renamePendingTile();
        // Puts the name an editor was left with on the document's file, and says where the tiles
        // are to come back to once the folder reports.
        void acceptTileEdit(DocumentTile&, AcceptEditEvent&);
        // The commands a tile offers, raised on the tile they are about.
        void showTileMenu(DocumentTile&, ContextPopupEvent&);
        void resetDrag();
        void handOffDrag();
        void finishDrop();
        void selectFiles(const FilePaths& paths);
        [[nodiscard]] bool canMoveSelection() const;
        void refreshCutItems();
        [[nodiscard]] FilePaths selectedPaths(const DocumentTile* pressed = nullptr) const;
        void transferFiles(const FilePaths&, DocumentTransfer);
        // Runs Open on the tile the list stands on. The stamp is the press behind the gesture.
        void openDocument(Control& presenter, InputStamp);
        void openTileInNewTab(const DocumentTile&);
        // Makes a file from the template, or an empty one, and puts an editor over its tile.
        void createNewFile(const DocumentTemplate*);
        void showTemplates(DropdownEvent&);
        // Under `initiator`, which is what asked for the deletion - the question it may raise
        // stands there.
        void deleteSelectedFiles(Control& initiator);
        // The file to stand on once the selection has gone: the first one left standing after it,
        // and the last one before it where the selection runs to the end of the list.
        [[nodiscard]] std::wstring fileNameAfterDeleting();
        // A selection with folders or edited documents requires one confirmation.
        [[nodiscard]] bool confirmDeleting(Control& initiator);
    private:
        static constexpr Shortcut k_newFolderShortcut{ L'N', { .shift = true, .ctrl = true } };
        static constexpr IconSize k_buttonIconSize{ 18.0f };
        const StorageTiles* m_storageTiles;
        // The tiles the page works over, and nullptr until the page that built them connects
        // them - which every command here runs after.
        IDocumentTiles* m_tiles{ nullptr };
        // Removing tiles during teardown can change the selection after the toolbar is gone.
        ScopedEventConnection m_selectionChanged{};
        ScopedEventConnection m_currentItemChanged{};
        // The document a rename is waiting on, named by its file rather than held as a tile: the
        // tiles may be rebuilt between the request and the tick that answers it.
        std::wstring m_fileNameToRename{};
        UiTimer m_renameTimer{};
        ScopedEventConnection m_dragSourceGone{};
        FileDragEvent m_drag{};
        std::wstring m_dragSourceName{};
        std::filesystem::path m_dropFolder{};
        bool m_dragCancelled{};
        InputStamp m_dragStamp{};
        UiTimer m_handoffTimer{};
        UiTimer m_dropTimer{};

        ToolbarMenuButton& m_newButton{ toolBar().add<ToolbarMenuButton>(
            k_buttonIconSize,
            ButtonViewMode::LeftIcon,
            Button::OnDrawIcon{ Icons::PlusMark::draw },
            m_storageTiles ? Text{ L"Add storage" } : Text{ L"New ", folder().kind().noun }
        ) };
        Button& m_newFolderButton{ toolBar().add<ToolButton>(
            k_buttonIconSize,
            ButtonViewMode::LeftIcon,
            Button::OnDrawIcon{ drawStorageIcon },
            TooltipText{ L"Create a folder here" },
            L"New folder"
        ) };
        Divider& m_dividerAfterNew{ toolBar().add<Divider>(Padding{ 4.0f }) };
        // The words and the icon come from the action. Mouse only leaves the focus, and with it
        // what the action acts on, on the tiles.
        SplitButton& m_cutButton{ toolBar().add<SplitButton>(
            k_buttonIconSize, ButtonViewMode::IconOnly, StdActions::cut, NavigationReach::No, MouseFocus::Keep
        ) };
        SplitButton& m_copyButton{ toolBar().add<SplitButton>(
            k_buttonIconSize, ButtonViewMode::IconOnly, StdActions::copy, NavigationReach::No, MouseFocus::Keep
        ) };
        Button& m_pasteButton{ toolBar().add<ToolButton>(
            k_buttonIconSize, ButtonViewMode::IconOnly, StdActions::paste, NavigationReach::No, MouseFocus::Keep
        ) };
        Button& m_deleteButton{ toolBar().add<ToolButton>(
            k_buttonIconSize,
            ButtonViewMode::IconOnly,
            StdActions::del,
            NavigationReach::No,
            MouseFocus::Keep
        ) };
        Divider& m_dividerAfterDelete{ toolBar().add<Divider>(Padding{ 4.0f }) };
        Button& m_exploreButton{ toolBar().add<ToolButton>(
            k_buttonIconSize,
            ButtonViewMode::IconOnly,
            Button::OnDrawIcon{ Icons::OpenInExplorerIcon::draw },
            L"Open folder"
        ) };
        Button& m_propertiesButton{ toolBar().add<ToolButton>(
            k_buttonIconSize,
            ButtonViewMode::LeftIcon,
            Button::OnDrawIcon{ Icons::PropertiesIcon::draw },
            MouseFocus::Keep,
            L"Properties"
        ) };
        ToolbarMenuButton& m_viewButton{ toolBar().add<ToolbarMenuButton>(
            k_buttonIconSize,
            ButtonViewMode::LeftIcon,
            MouseFocus::Keep,
            TooltipText{ L"Choose how to display the list" },
            Text{ L"View" }
        ) };
    };

    export template<IsDocumentTiles ListType = DocumentsList>
        // The home page over a list of the named type, built as its scrolling body. See Documents
        class DocumentsHomePage : public DocumentsHomePageBase
    {
    public:
        template<typename... Args>
        explicit DocumentsHomePage(const CreateParams&, Args&&...);
    public:
        // The list the page was built over, as its own type.
        [[nodiscard]] ListType& list() { return m_list; }
    private:
        class ListBox final : public ScrollBoxWith<ListType>
        {
        public:
            using ScrollBoxWith<ListType>::ScrollBoxWith;
        protected:
            void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
            void nestedPressUp(PressUpEvent& event) override;
        };
    private:
        // **The box is the page's, not the list's** - the list is the view alone. The window gives
        // the tiles the whole of its room, so what scrolls them stands here.
        ScrollBoxWith<ListType>& m_listBox;
        ListType& m_list;
    };


    //-------------------------------------------------------------------------


    // DocumentsHomePageBase

    template<typename... Args>
    DocumentsHomePageBase::DocumentsHomePageBase(const CreateParams& params, Args&&... args)
        :
        DocumentsBasePage{ params, std::forward<Args>(args)... },
        // The application home is the listing over the browser's registered folders.
        m_storageTiles{ READ_PROPERTY(StorageTilesView, StorageTilesView{}).tiles }
    {
        if (!m_storageTiles && folder().templates().size() > 1)
        {
            m_newButton.onDropdown([this](DropdownEvent& event) {
                showTemplates(event);
            });
        }
        else
        {
            m_newButton.secondaryPart()->setVisible(false);
            m_newButton.onClick([this](ClickEvent&) {
                if (m_storageTiles)
                {
                    editStorage(nullptr);
                    return;
                }
                const DocumentTemplates& templates = folder().templates();
                createNewFile(templates.empty() ? nullptr : &templates.front());
            });
        }
        // A folder the platform could not name is nowhere to make a file.
        m_newButton.onGetState([this](GetStateEvent& event) {
            event.state.enabled = m_storageTiles || storageFolder().canWrite();
            event.stopPropagation();
        });
        m_newFolderButton.setVisible(!m_storageTiles);
        m_cutButton.setVisible(!m_storageTiles);
        m_copyButton.setVisible(!m_storageTiles);
        m_pasteButton.setVisible(!m_storageTiles);
        m_cutButton.secondaryPart()->onAdjustTooltip([](AdjustTooltipEvent& event) {
            event.text = Text{ L"Move the selection to a folder" };
        });
        m_copyButton.secondaryPart()->onAdjustTooltip([](AdjustTooltipEvent& event) {
            event.text = Text{ L"Copy the selection to a folder" };
        });
        m_cutButton.onDropdown([this](DropdownEvent&) {
            transferFiles(selectedPaths(), DocumentTransfer::Move);
        });
        m_copyButton.onDropdown([this](DropdownEvent&) {
            transferFiles(selectedPaths(), DocumentTransfer::Copy);
        });
        m_newFolderButton.onGetState([this](GetStateEvent& event) {
            event.state.enabled = !m_storageTiles && storageFolder().canWrite();
            event.stopPropagation();
        });
        m_newFolderButton.onGetShortcut([](GetShortcutEvent& event) {
            event.shortcut = k_newFolderShortcut;
        });
        m_newFolderButton.onClick([this](ClickEvent&) {
            createNewFolder();
        });
        // Connected here rather than given to the timer as a construction property: MSVC rejects
        // a this-capturing lambda in a default member initializer.
        m_handoffTimer.onTick([this](TimerEvent&) {
            handOffDrag();
        });
        m_dropTimer.onTick([this](TimerEvent&) {
            finishDrop();
        });
        m_renameTimer.onTick([this](TimerEvent&) {
            renamePendingTile();
        });

        m_exploreButton.onClick([this](ClickEvent&) {
            openFolder();
        });
        m_exploreButton.onGetState([this](GetStateEvent& event) {
            std::error_code errorCode;
            const DocumentsFolder* storage = folderToExplore();
            event.state.enabled = storage && storage->available()
                && std::filesystem::is_directory(storage->directory(), errorCode);
            event.stopPropagation();
        });
        m_propertiesButton.onGetState([this](GetStateEvent& event) {
            event.state.enabled = availableTile() != nullptr;
            event.stopPropagation();
        });
        m_propertiesButton.onClick([this](ClickEvent&) {
            showProperties();
        });
    }

    // DocumentsHomePage

    template<IsDocumentTiles ListType>
    template<typename... Args>
    DocumentsHomePage<ListType>::DocumentsHomePage(const CreateParams& params, Args&&... args)
        :
        DocumentsHomePageBase{ params, std::forward<Args>(args)... },
        m_listBox{ createBody<ListBox>(
            HostProps{
                ScrollBars::Vertical,
                Elements::Page
            },
            BodyProps{
                &storageFolder(),
                savedListViewMode(),
                DocumentStorageView{ &storageFolder(), primaryStorage() },
                StorageTilesView{ storageTiles() },
                storageTiles() ? SelectionMode::None : SelectionMode::Multi,
                storageTiles() ? DragMode::EasySelect : DragMode::LiveShuffle,
                editHandler(),
                menuHandler()
            }
        ) },
        m_list{ m_listBox.body() }
    {
        setCurrentItem(m_listBox);
        const auto updateScrollBars = [this]() {
            m_listBox.setScrollBars(m_list.listViewMode() == DocumentListViewMode::List
                ? ScrollBars::Horizontal : ScrollBars::Vertical);
        };
        updateScrollBars();
        m_list.view().connectEvent([updateScrollBars](DocumentListViewModeChangeEvent&) {
            updateScrollBars();
        });
        m_listBox.template createTopBar<DocumentListHeader>(m_list);
        connectTiles(m_list);
    }

    template<IsDocumentTiles ListType>
    void DocumentsHomePage<ListType>::ListBox::alignContent(AlignEvent& event,
        const ScaledPosition position, ScaledSize& size)
    {
        ScrollBox::alignContent(event, position, size);

        ListType& list = this->body();
        if (list.view().selectionMode() != SelectionMode::Multi)
        {
            return;
        }

        // Filling the selection area before layout would stretch the rows or columns.
        const FloatRect& viewport = this->bodyRect();
        this->setControlScaledSize(list, {
            std::max(list.scaledWidth(), viewport.width()),
            std::max(list.scaledHeight(), viewport.height())
        });
    }

    template<IsDocumentTiles ListType>
    void DocumentsHomePage<ListType>::ListBox::nestedPressUp(PressUpEvent& event)
    {
        ScrollBox::nestedPressUp(event);
        // Auto-scroll consumes the release at the edge. The page still needs the drop location.
        if (this->template parentAs<DocumentsHomePage<ListType>>().draggingItems())
        {
            event.handled.propagationStopped = false;
        }
    }
}
