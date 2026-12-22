module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Documents.List;

import ClaFi.Documents.Folder;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.Label;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;
import ClaFi.Controls.Base.Container;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.Context.AppContext;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    // How a document list arranges its items and their fields. See Documents
    export enum class DocumentListViewMode
    {
        LargeIcons,
        List,
        Details,
        Tiles
    };

    export constexpr DocumentListViewMode k_defaultDocumentListViewMode = DocumentListViewMode::LargeIcons;
    export constexpr std::array k_documentListViewModes{
        DocumentListViewMode::LargeIcons,
        DocumentListViewMode::List,
        DocumentListViewMode::Details,
        DocumentListViewMode::Tiles
    };

    export [[nodiscard]] std::wstring_view listViewModeName(DocumentListViewMode);
    export void drawListViewIcon(DrawIconEvent&, DocumentListViewMode);

    struct DocumentItemLayout;
    struct DocumentMetadata
    {
        enum class SecondaryTextKind
        {
            Unread,
            Description,
            FileInfo
        };

        std::wstring secondaryText{};
        std::wstring modifiedTimeText{};
        std::wstring fileSizeText{};
        std::error_code descriptionError{};
        std::error_code modifiedTimeError{};
        std::error_code sizeError{};
        SecondaryTextKind secondaryTextKind{ SecondaryTextKind::Unread };
        bool detailsReady{};
    };

    export template<typename... Args>
    concept IsDocumentListArgs = ((!std::same_as<std::decay_t<Args>, ButtonLayout>
        && !std::same_as<std::decay_t<Args>, DropdownItemLayout>
        && !std::same_as<std::decay_t<Args>, Orientation>
        && !std::same_as<std::decay_t<Args>, LaneSize>
        && !std::same_as<std::decay_t<Args>, ItemSizing>) && ...);

    export template<typename... Args>
    concept IsDocumentItemArgs = ((!std::same_as<std::decay_t<Args>, ButtonLayout>
        && !std::same_as<std::decay_t<Args>, DropdownItemLayout>
        && !std::same_as<std::decay_t<Args>, DocumentListViewMode>
        && !std::same_as<std::decay_t<Args>, IndicatorPlacement>
        && !std::same_as<std::decay_t<Args>, IconSize>
        && !std::same_as<std::decay_t<Args>, HorizontalTextAnchor>
        && !std::same_as<std::decay_t<Args>, WordWrap>) && ...);

    // What a tile stands for, stated when it is built.
    export struct DocumentTileData
    {
        DocumentsFolder* folder;        // the folder the file stands in, which draws the mark
        std::filesystem::path path;     // the file the tile stands for
        bool storage{ false };
        bool subfolder{ false };
    };

    export struct StorageTile
    {
        DocumentsFolder* folder;
        std::wstring id;
    };

    export using StorageTiles = std::vector<StorageTile>;

    export struct StorageTilesView
    {
        const StorageTiles* tiles{};
    };

    export class DocumentsListBase;

    // One file, folder or storage in a document list. See Documents
    export class DocumentTile : public WithInPlaceEdit<ButtonSurface>
    {
        friend class DocumentsListBase;
        friend class DocumentListHeader;
    public:
        template<typename... Args>
            requires IsDocumentItemArgs<Args...>
        explicit DocumentTile(const CreateParams&, Args&&...);
        ~DocumentTile() override;
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"DocumentTile"; }
        [[nodiscard]] DocumentsFolder& folder() const { return *m_data.folder; }
        [[nodiscard]] const std::filesystem::path& path() const { return m_data.path; }
        [[nodiscard]] DocumentsFolder* storage() const { return m_data.storage ? m_data.folder : nullptr; }
        [[nodiscard]] bool isSubfolder() const { return m_data.subfolder; }
        [[nodiscard]] std::wstring fileName() const;
        [[nodiscard]] std::wstring stem() const;
        void setCut(bool cut);
    protected:
        [[nodiscard]] EditorAccess editorAccess() const override;
        void drawIcon(DrawIconEvent&) override;
        [[nodiscard]] bool usesPreviewSurface() const;
        [[nodiscard]] FloatPoint editorMaxTextSize(const FloatRect& textRect) const override;
        ScaledSize contentAroundText(AlignEvent&, ScaledSize text) const override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void adjustText(AdjustTextEvent&) const override;
        [[nodiscard]] bool acceptsRightDrag() const override { return !storage(); }
        void adjustTextRect(AdjustTextRectEvent&) const override;
        void paintOverlay(PaintEvent&) override;
        void paintOwnText(PaintEvent&) override;
        void mouseMove(MouseMoveEvent&) override;
        [[nodiscard]] bool overTextAnswer(OverTextAnswer&) override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
    private:
        using Base = WithInPlaceEdit<ButtonSurface>;

        struct TextRegions
        {
            FloatRect name{};
            FloatRect secondary{};
            FloatRect last{};
        };
    private:
        void initializeLayout();
        void applyItemLayout(const DocumentItemLayout&);
        [[nodiscard]] TextRegions textRegions(AdjustTextRectEvent&) const;
        [[nodiscard]] FloatRect secondaryTextBounds() const;
        void drawFields(PaintEvent&, const TextRegions&, bool header) const;
    private:
        const DocumentTileData m_data;
        bool m_isCut{};
        const DocumentItemLayout* m_itemLayout{};
        std::unique_ptr<DocumentMetadata> m_metadata{};
        DocumentsListBase* m_list{};
        bool m_tooltipRequested{};
        bool m_isPointerOverSecondaryText{};
    };

    export using DocumentTiles = std::vector<DocumentTile*>;

    // A name has been typed over a tile, for a host that owns the file the name is kept on.
    export using DocumentEditHandler = std::function<void(DocumentTile&, AcceptEditEvent&)>;

    // A tile is about to raise a menu. Connected to the tile rather than reached from the list: a
    // context popup is answered where it is raised and travels no further.
    export using DocumentMenuHandler = std::function<void(DocumentTile&, ContextPopupEvent&)>;

    export void drawStorageIcon(DrawIconEvent&);

    // What a home page works over: tiles keyed by file name, in a view. See Documents
    export class IDocumentTiles
    {
    public:
        virtual ~IDocumentTiles() = default;
    public:
        EventConnection onListViewModeChange(auto&&... args);
        EventConnection onDocumentsRebuilt(auto&&... args);
    public:
        [[nodiscard]] virtual DocumentListViewMode listViewMode() const = 0;
        virtual void setListViewMode(DocumentListViewMode) = 0;
        // The view the tiles stand in - the selection, the current item, the clicks.
        [[nodiscard]] virtual StackView& view() = 0;
        // Every tile, in the order it is listed.
        [[nodiscard]] virtual DocumentTiles tiles() = 0;
        // The tile at the hit control or above it, or nullptr outside the tiles.
        [[nodiscard]] virtual DocumentTile* tileContaining(Control* hit) = 0;
        // The tile standing for this file, and nullptr where the list holds none.
        [[nodiscard]] virtual DocumentTile* tileByFileName(std::wstring_view) = 0;
        // The tile the current item is on, which is the document the list stands for.
        [[nodiscard]] virtual DocumentTile* currentTile() const = 0;
        // The file the list stands on, and nothing where it stands on no tile.
        [[nodiscard]] virtual std::wstring currentFileName() const = 0;
        virtual void setCurrentFileName(std::wstring_view) = 0;
        // The file to stand on once the tiles have been built afresh - for a document whose file is
        // written but whose tile does not exist yet. Spent by the rebuild that reads it.
        virtual void selectFileNameAfterRebuild(std::wstring_view) = 0;
        virtual void rebuild() {}
    };

    // The tiles have been built afresh, and stand on whichever they were asked to.
    export struct DocumentsRebuiltEvent : public Event
    {
        explicit DocumentsRebuiltEvent(IDocumentTiles& tiles);
        IDocumentTiles& tiles;   // the tiles that were rebuilt
    };

    export struct DocumentListViewModeChangeEvent : public EventOf<IDocumentTiles>
    {
        using EventOf<IDocumentTiles>::EventOf;
    };

    EventConnection IDocumentTiles::onListViewModeChange(auto&&... args)
    {
        return view().connectEvent<DocumentListViewModeChangeEvent>(std::forward<decltype(args)>(args)...);
    }

    EventConnection IDocumentTiles::onDocumentsRebuilt(auto&&... args)
    {
        return view().connectEvent<DocumentsRebuiltEvent>(std::forward<decltype(args)>(args)...);
    }

    // The fixed headings of a document list in Details mode.
    export class DocumentListHeader : public Label
    {
    public:
        DocumentListHeader(const CreateParams&, IDocumentTiles&);
    protected:
        void paintOwnText(PaintEvent&) override;
    private:
        void updateVisibility();
    private:
        IDocumentTiles& m_items;
        ScopedEventConnection m_viewModeChangeConnection{};
        ScopedEventConnection m_documentsRebuiltConnection{};
    };

    // Builds the tiles of a folder and restores selection by name. See Documents
    export class DocumentsListBase : public StackView, public IDocumentTiles, private DocumentsFolder::IListener
    {
    public:
        ~DocumentsListBase() override;
    public:
        // The layout of the whole list. See Documents#documentlistviewmode
        DECLARE_PROPERTY_STORAGE(DocumentListViewMode, listViewMode, k_defaultDocumentListViewMode)
    public:
        // Raised once after the new layout has been applied to every item.
        DECLARE_EVENT(DocumentListViewModeChangeEvent, OnListViewModeChange, onListViewModeChange)
    public:
        [[nodiscard]] DocumentListViewMode listViewMode() const override { return m_listViewMode; }
        void setListViewMode(DocumentListViewMode) override;
        [[nodiscard]] StackView& view() override { return *this; }
        [[nodiscard]] DocumentTiles tiles() override;
        [[nodiscard]] DocumentTile* tileContaining(Control* hit) override;
        [[nodiscard]] DocumentTile* tileByFileName(std::wstring_view) override;
        [[nodiscard]] DocumentTile* currentTile() const override;
        [[nodiscard]] std::wstring currentFileName() const override;
        void setCurrentFileName(std::wstring_view) override;
        void selectFileNameAfterRebuild(std::wstring_view) override;
        void rebuild() override;
    protected:
        template<typename... Args>
        explicit DocumentsListBase(const CreateParams&, DocumentsFolder&, Args&&...);
        [[nodiscard]] bool showsStorages() const { return m_storages != nullptr; }
        // Call after building the optional group that holds the tiles. See Documents#documentslistbase
        void initializeTiles(StackPanel* group = nullptr);
        virtual DocumentTile& addFileTile(const DocumentTileData&, const Text&);
    private:
        friend class DocumentTile;
        using StackView::setOrientation;
        using StackView::setItemSizing;
        using StackView::setLaneSize;
        struct TooltipFields;
        class MetadataReader;
        struct StopReader
        {
            void operator()(MetadataReader*) const;
        };
    private:
        void documentsFolderChanged() override { rebuild(); }
        [[nodiscard]] StackPanelBase& itemPanel();
        DocumentTile& addTile(const DocumentTileData&, const Text&);
        void connectTile(DocumentTile&);
        void populate();
        void applyLayout();
        void startMetadataRead(const DocumentTiles&);
        [[nodiscard]] TooltipFields tooltipFields();
        void addTooltip(DocumentTile&, Text&);
        void addFileTooltip(DocumentTile&, Text&, const TooltipFields&);
        void addStorageTooltip(const DocumentsFolder&, Text&, const TooltipFields&) const;
        void applyReadyMetadata();
        void captureScrollAnchor(const DocumentTiles&, DocumentListViewMode next);
        void restoreScrollPosition();
    private:
        DocumentsFolder& m_folder;
        const StorageTiles* m_storages;
        DocumentEditHandler m_editDocument{};
        DocumentMenuHandler m_tileMenu{};
        StackPanel* m_tileGroup{};
        std::wstring m_pendingSelectionFileName{};
        DocumentDescriptionReader m_descriptionReader{};
        std::unique_ptr<MetadataReader, StopReader> m_metadataReader{};
        UiTimer m_metadataPollTimer{};
        UiTimer m_viewModeChangeTimer{};
        ScopedEventConnection m_editFinishedConnection{};
        ScopedEventConnection m_editedTileDestroyConnection{};
        std::optional<DocumentListViewMode> m_pendingViewMode{};
        bool m_isChangingViewMode{};
        bool m_trackingPosition{};
        ScopedEventConnection m_formAlignedConnection{};
        std::wstring m_scrollAnchorFileName{};
        float m_scrollAnchorOffsetY{};
    };

    // The contents of a folder or the list of storages. See Documents
    export class DocumentsList : public DocumentsListBase
    {
    public:
        template<typename... Args>
            requires IsDocumentListArgs<Args...>
        explicit DocumentsList(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"DocumentsList"; }
    };


    //-----------------------------------------------------------------------------


    template<typename... Args>
        requires IsDocumentItemArgs<Args...>
    DocumentTile::DocumentTile(const CreateParams& params, Args&&... args)
        :
        Base{
            params,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            Elements::ToolButton,
            ShowSelectionOnSurface::Yes,
            IndicatorVisibility::Hover,
            HorizontalAlign::Fill,
            std::forward<Args>(args)...
        },
        // The file or storage represented by this item.
        m_data{ REQUIRE_PROPERTY(DocumentTileData) }
    {
        initializeLayout();
    }

    template<typename... Args>
    DocumentsListBase::DocumentsListBase(const CreateParams& params, DocumentsFolder& folder, Args&&... args)
        :
        StackView{ params, std::forward<Args>(args)... },
        INIT_PROPERTY(listViewMode),
        m_folder{ folder },
        // The storage entries to show on Home.
        m_storages{ READ_PROPERTY(StorageTilesView, StorageTilesView{}).tiles },
        // Handles a file or folder rename. Omit to disable renaming.
        m_editDocument{ READ_PROPERTY(DocumentEditHandler, nullptr) },
        // Opens the context menu for a file, folder or storage.
        m_tileMenu{ READ_PROPERTY(DocumentMenuHandler, nullptr) }
    {
        m_metadataPollTimer.onTick(this, &DocumentsListBase::applyReadyMetadata);
        m_viewModeChangeTimer.onTick([this](TimerEvent&) {
            if (m_pendingViewMode)
            {
                setListViewMode(*m_pendingViewMode);
            }
        });
    }

    // DocumentsList

    template<typename... Args>
        requires IsDocumentListArgs<Args...>
    DocumentsList::DocumentsList(const CreateParams& params, Args&&... args)
        :
        DocumentsListBase{
            params,
            *REQUIRE_PROPERTY(DocumentsFolder*), // The folder to display and watch for changes.
            // Top, not Fill: a body that fills is handed the viewport, and a wrapping stack shares
            // that height out among its lanes. Aligned Top the list keeps the height it measured.
            VerticalAlign::Top,
            Padding{ 12.0f, 4.0f },
            PlaceholderText{ ColoredText{
                InkGrade::Subtle,
                L"No ",
                // What the folder calls its documents, for the text an empty list shows.
                REQUIRE_PROPERTY(DocumentsFolder*)->kind().pluralName
            } },
            // What a list of documents is for is picking one, so a stated selection mode is what
            // makes it more than that. Said ahead of the caller's own props, which are read after
            // these and stand in their place - see Props::get.
            SelectionMode::None,
            std::forward<Args>(args)...
        }
    {
        if (showsStorages())
        {
            setPlaceholderText(Text{ ColoredText{ InkGrade::Subtle, L"No storages" } });
        }
        initializeTiles();
    }
}
