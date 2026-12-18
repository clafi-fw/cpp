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
        enum class Caption
        {
            Unread,
            Description,
            FileInfo
        };

        std::wstring secondLine{};
        std::wstring modified{};
        std::wstring size{};
        std::error_code descriptionError{};
        std::error_code timeError{};
        std::error_code sizeError{};
        Caption caption{ Caption::Unread };
        bool detailsReady{};
    };

    export template<typename... Args>
    concept IsDocumentListArgs = ((!std::same_as<std::decay_t<Args>, ButtonViewMode>
        && !std::same_as<std::decay_t<Args>, ItemsViewMode>
        && !std::same_as<std::decay_t<Args>, Orientation>
        && !std::same_as<std::decay_t<Args>, LaneSize>
        && !std::same_as<std::decay_t<Args>, ItemSizing>) && ...);

    export template<typename... Args>
    concept IsDocumentItemArgs = ((!std::same_as<std::decay_t<Args>, ButtonViewMode>
        && !std::same_as<std::decay_t<Args>, ItemsViewMode>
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
        [[nodiscard]] EditorMode editorMode() const override;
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
        [[nodiscard]] FloatRect secondaryBounds() const;
        void drawFields(PaintEvent&, const TextRegions&, bool header) const;
    private:
        const DocumentTileData m_data;
        bool m_cut{};
        const DocumentItemLayout* m_layout{};
        std::unique_ptr<DocumentMetadata> m_metadata{};
        DocumentsListBase* m_list{};
        bool m_tooltipRequested{};
        bool m_overSecondary{};
    };

    export using DocumentTiles = std::vector<DocumentTile*>;

    // A name has been typed over a tile, for a host that owns the file the name is kept on.
    export using DocumentEditHandler = std::function<void(DocumentTile&, AcceptEditEvent&)>;

    // A tile is about to raise a menu. Connected to the tile rather than reached from the list: a
    // context popup is answered where it is raised and travels no further.
    export using DocumentMenuHandler = std::function<void(DocumentTile&, ContextPopupEvent&)>;

    export void drawStorageIcon(DrawIconEvent&);

    export template<typename Parent>
    DocumentTile& addStorageTile(Parent& parent, const StorageTile& storage,
        const DocumentMenuHandler& menu)
    {
        DocumentTile& tile = parent.template add<DocumentTile>(
            DocumentTileData{ storage.folder, std::filesystem::path{ storage.id }, true },
            IndicatorStyle::Check,
            Text{ storage.folder->name() }
        );
        if (menu)
        {
            tile.onContextPopup([menu, &tile](ContextPopupEvent& event) {
                menu(tile, event);
            });
        }
        return tile;
    }

    export template<typename Parent>
    void addFolderTiles(Parent& panel, DocumentsFolder& folder, const DocumentEditHandler& edit,
        const DocumentMenuHandler& menu)
    {
        for (const std::filesystem::path& path : folder.subfolders())
        {
            DocumentTile& tile = panel.template add<DocumentTile>(
                DocumentTileData{ .folder = &folder, .path = path, .subfolder = true },
                IndicatorStyle::Check,
                Text{ path.filename().wstring() }
            );
            if (edit)
            {
                tile.onAcceptEdit([edit, &tile](AcceptEditEvent& event) {
                    edit(tile, event);
                });
            }
            if (menu)
            {
                tile.onContextPopup([menu, &tile](ContextPopupEvent& event) {
                    menu(tile, event);
                });
            }
        }
    }

    // What a home page works over: tiles keyed by file name, in a view. See Documents
    export class IDocumentTiles
    {
    public:
        virtual ~IDocumentTiles() = default;
    public:
        [[nodiscard]] virtual DocumentListViewMode listViewMode() const = 0;
        virtual void setListViewMode(DocumentListViewMode) = 0;
        // The view the tiles stand in - the selection, the current item, the clicks.
        [[nodiscard]] virtual StackView& view() = 0;
        // Every tile, in the order it is listed.
        [[nodiscard]] virtual DocumentTiles tiles() = 0;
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
        ScopedEventConnection m_modeChanged{};
        ScopedEventConnection m_rebuilt{};
    };

    // The common layout and selection of document lists. See Documents
    export class DocumentsListBase : public StackView, public IDocumentTiles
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
        [[nodiscard]] DocumentTile* currentTile() const override;
        [[nodiscard]] std::wstring currentFileName() const override;
        void setCurrentFileName(std::wstring_view) override;
    protected:
        template<typename... Args>
        explicit DocumentsListBase(const CreateParams&, Args&&...);
        void rememberSelection();
        void finishRebuild(std::wstring_view fileName);
        [[nodiscard]] virtual StackPanelBase& itemPanel() { return *this; }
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
        void applyLayout();
        void readMetadata(const DocumentTiles&);
        [[nodiscard]] TooltipFields tooltipFields();
        void addTooltip(DocumentTile&, Text&);
        void addFileTooltip(DocumentTile&, Text&, const TooltipFields&);
        void addStorageTooltip(const DocumentsFolder&, Text&, const TooltipFields&) const;
        void collectMetadata();
        void rememberPosition(const DocumentTiles&, DocumentListViewMode next);
        void restorePosition();
    private:
        DocumentDescriptionReader m_descriptionReader{};
        std::unique_ptr<MetadataReader, StopReader> m_reader{};
        UiTimer m_readTimer{};
        UiTimer m_changeTimer{};
        ScopedEventConnection m_editFinished{};
        ScopedEventConnection m_editedTileGone{};
        std::optional<DocumentListViewMode> m_pendingMode{};
        bool m_changingMode{};
        bool m_trackingPosition{};
        ScopedEventConnection m_aligned{};
        std::set<std::wstring> m_selectedNames{};
        std::wstring m_anchorName{};
        float m_anchorOffset{};
    };

    // The contents of a folder or the list of storages. See Documents
    export class DocumentsList : public DocumentsListBase, public DocumentsFolder::IListener
    {
    public:
        template<typename... Args>
            requires IsDocumentListArgs<Args...>
        explicit DocumentsList(const CreateParams&, Args&&...);
        ~DocumentsList() override;
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"DocumentsList"; }
        [[nodiscard]] DocumentTiles tiles() override;
        [[nodiscard]] DocumentTile* tileByFileName(std::wstring_view) override;
        void selectFileNameAfterRebuild(std::wstring_view) override;
        // Builds every tile from the folder as it stands now, and comes back to the file the list
        // was on.
        void rebuild() override;
    protected:
        void documentsFolderChanged() override { rebuild(); }
    private:
        DocumentTile& addTile(const std::filesystem::path&);
    private:
        DocumentsFolder& m_folder;
        const StorageTiles* m_storages;
        // What a tile's own name is kept on, and nothing where the list does not rename. A tile
        // with no handler connected offers no Rename at all - see WithInPlaceEdit.
        DocumentEditHandler m_editDocument{};
        // What a tile raises a menu with, and nothing where the list has no commands to offer.
        DocumentMenuHandler m_tileMenu{};
        // The file to stand on after the next rebuild, named rather than held as a tile: the tiles
        // the list holds now are the ones the rebuild takes down.
        std::wstring m_fileNameToSelect{};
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
    DocumentsListBase::DocumentsListBase(const CreateParams& params, Args&&... args)
        :
        StackView{ params, std::forward<Args>(args)... },
        INIT_PROPERTY(listViewMode)
    {
        m_readTimer.onTick([this](TimerEvent&) {
            collectMetadata();
        });
        m_changeTimer.onTick([this](TimerEvent&) {
            if (m_pendingMode)
            {
                setListViewMode(*m_pendingMode);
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
            // Top, not Fill: a body that fills is handed the viewport, and a wrapping stack shares
            // that height out among its lanes. Aligned Top the list keeps the height it measured.
            VerticalAlign::Top,
            Padding{ 12.0f, 4.0f },
            PlaceHolderText{ ColoredText{
                InkGrade::Subtle,
                L"No ",
                // What the folder calls its documents, for the text an empty list shows.
                REQUIRE_PROPERTY(DocumentsFolder*)->kind().nounPlural
            } },
            // What a list of documents is for is picking one, so a stated selection mode is what
            // makes it more than that. Said ahead of the caller's own props, which are read after
            // these and stand in their place - see Props::get.
            SelectionMode::None,
            DragMode::EasySelect,
            std::forward<Args>(args)...
        },
        // The folder the list shows, which outlives it.
        m_folder{ *REQUIRE_PROPERTY(DocumentsFolder*) },
        // A browser home lists storage folders in the document grid.
        m_storages{ READ_PROPERTY(StorageTilesView, StorageTilesView{}).tiles },
        // The host's answer to a name typed over a tile, where it wants one.
        m_editDocument{ READ_PROPERTY(DocumentEditHandler, nullptr) },
        // The host's answer to a tile raising its menu, where it wants one.
        m_tileMenu{ READ_PROPERTY(DocumentMenuHandler, nullptr) }
    {
        if (m_storages)
        {
            setPlaceHolderText(Text{ ColoredText{ InkGrade::Subtle, L"No storages" } });
        }
        m_folder.listeners().insert(this);
        rebuild();
    }
}
