module ClaFi.Documents.List;

import ClaFi.Documents.Folder;

import ClaFi.Icons.FolderIcon;
import ClaFi.Icons.ListViews;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;

import ClaFi.Icons.MessageIcons;
import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    enum class DocumentCaption
    {
        Wrapped,
        SingleLine,
        Description,
        Columns
    };

    struct DocumentItemLayout
    {
        ButtonViewMode buttonViewMode;
        IconSize iconSize;
        IndicatorPlacement indicator;
        DocumentCaption caption;
        float preferredWidth{};
    };

    namespace
    {
        struct DocumentListLayout
        {
            std::wstring_view name;
            void (*drawIcon)(DrawIconEvent&);
            Orientation orientation;
            ItemSizing sizing;
            LaneSize laneSize;
            float spacing;
            DocumentItemLayout item;
        };

        constexpr DocumentListLayout k_largeIcons{
            L"Large icons", Icons::ListViews::drawLargeIcons,
            Orientation::HorizontalWrap, ItemSizing::EqualFit, {}, 4.0f,
            { ButtonViewMode::TopCenterIcon, IconSize{ 102.4f, 64.0f },
                IndicatorPlacement::TopLeftIn, DocumentCaption::Wrapped }
        };
        constexpr DocumentListLayout k_list{
            L"List", Icons::ListViews::drawList,
            Orientation::VerticalWrap, ItemSizing::Natural, {}, 1.0f,
            { ButtonViewMode::LeftIcon, IconSize{ 16.0f },
                IndicatorPlacement::LeftCenter, DocumentCaption::SingleLine }
        };
        constexpr DocumentListLayout k_details{
            L"Details", Icons::ListViews::drawDetails,
            Orientation::Vertical, ItemSizing::Natural, {}, 1.0f,
            { ButtonViewMode::LeftIcon, IconSize{ 18.0f },
                IndicatorPlacement::LeftCenter, DocumentCaption::Columns }
        };
        constexpr DocumentListLayout k_tiles{
            L"Tiles", Icons::ListViews::drawTiles,
            Orientation::HorizontalWrap, ItemSizing::EqualFit, {}, 4.0f,
            { ButtonViewMode::LeftIcon, IconSize{ 36.0f },
                IndicatorPlacement::LeftCenter, DocumentCaption::Description, 280.0f }
        };

        [[nodiscard]] const DocumentListLayout& layoutFor(const DocumentListViewMode mode)
        {
            switch (mode)
            {
                case DocumentListViewMode::LargeIcons:
                    return k_largeIcons;
                case DocumentListViewMode::List:
                    return k_list;
                case DocumentListViewMode::Details:
                    return k_details;
                case DocumentListViewMode::Tiles:
                    return k_tiles;
            }
            noReach("Unknown document list view mode");
        }

        [[nodiscard]] std::wstring fileSummary(const DocumentMetadata& data)
        {
            if (data.timeError && data.sizeError)
            {
                return L"-";
            }
            if (data.timeError)
            {
                return data.size + L" bytes";
            }
            if (data.sizeError)
            {
                return data.modified + L" UTC";
            }
            return data.modified + L" UTC   " + data.size + L" bytes";
        }

        // The column header and the list's tooltip use the same row to measure the columns.
        [[nodiscard]] const DocumentTile* columnSample(IDocumentTiles& list)
        {
            if (const DocumentTile* current = list.currentTile())
            {
                return current;
            }
            const DocumentTiles items = list.tiles();
            return items.empty() ? nullptr : items.front();
        }

        void drawField(PaintEvent& event, const FloatRect& bounds, const std::wstring_view value,
            const HorizontalTextAnchor anchor, const InkGrade ink)
        {
            if (bounds.empty() || value.empty())
            {
                return;
            }
            ControlPaintContext context = event.controlContext();
            context.currentMatch = {};
            const Text text{ ColoredText{ ink, value } };
            Control::textEngine().drawText(context, bounds,
                text, { VerticalTextAnchor::Center, anchor }, nullptr, false, nullptr);
        }
    }

    std::wstring_view listViewModeName(const DocumentListViewMode mode)
    {
        return layoutFor(mode).name;
    }

    void drawListViewIcon(DrawIconEvent& event, const DocumentListViewMode mode)
    {
        layoutFor(mode).drawIcon(event);
    }

    DocumentTile::~DocumentTile() = default;

    std::wstring DocumentTile::fileName() const
    {
        return path().filename().wstring();
    }

    std::wstring DocumentTile::stem() const
    {
        return isSubfolder() ? fileName() : path().stem().wstring();
    }

    EditorMode DocumentTile::editorMode() const
    {
        const bool writable = isSubfolder() ? folder().canChangeFolder(path())
            : !storage() && folder().canWriteFile(path());
        return writable ? Base::editorMode() : EditorMode::None;
    }

    void DocumentTile::drawIcon(DrawIconEvent& event)
    {
        if (storage() || isSubfolder())
        {
            drawStorageIcon(event);
            return;
        }
        folder().drawIcon(fileName(), event);
    }

    bool DocumentTile::usesPreviewSurface() const
    {
        return m_layout->caption == DocumentCaption::Wrapped;
    }

    FloatPoint DocumentTile::editorMaxTextSize(const FloatRect& textRect) const
    {
        return wordWrap() ? Base::editorMaxTextSize(textRect) : FloatPoint{};
    }

    ScaledSize DocumentTile::contentAroundText(AlignEvent& event, ScaledSize text) const
    {
        if (m_layout->caption == DocumentCaption::Description)
        {
            text.y *= 2.0f;
        }
        return Base::contentAroundText(event, text);
    }

    void DocumentTile::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& size)
    {
        // A wrapping caption can measure as wide as the preview even in a narrower lane.
        const float width = size.x;
        Base::alignContent(event, position, size);
        size.x = std::min(size.x, width);
    }

    void DocumentTile::adjustText(AdjustTextEvent& event) const
    {
        Base::adjustText(event);
        // Keep the extension out of the stored caption used by the rename editor.
        if (m_layout->caption == DocumentCaption::SingleLine && !storage() && !isSubfolder())
        {
            event.text << folder().kind().extension;
        }
    }

    void DocumentTile::adjustTextRect(AdjustTextRectEvent& event) const
    {
        event.textBounds = textRegions(event).name;
    }

    void DocumentTile::setCut(const bool cut)
    {
        if (m_cut != cut)
        {
            m_cut = cut;
            invalidate();
        }
    }

    void DocumentTile::paintOverlay(PaintEvent& event)
    {
        Base::paintOverlay(event);
        if (m_cut)
        {
            event.canvas().fillRectangle(event.viewport(), event.surfaceRgb().withOpacity(0.52f));
        }
    }

    void DocumentTile::paintOwnText(PaintEvent& event)
    {
        Base::paintOwnText(event);
        if (m_layout->caption == DocumentCaption::Description
            || m_layout->caption == DocumentCaption::Columns)
        {
            AdjustTextRectEvent bounds{ *this, event };
            drawFields(event, textRegions(bounds), false);
        }
    }

    FloatRect DocumentTile::secondaryBounds() const
    {
        if (m_layout->caption != DocumentCaption::Description
            && !(storage() && m_layout->caption == DocumentCaption::Columns))
        {
            return {};
        }
        AdjustTextRectEvent bounds{ formContext(), *this, boundsInForm() };
        return textRegions(bounds).secondary;
    }

    void DocumentTile::mouseMove(MouseMoveEvent& event)
    {
        Base::mouseMove(event);
        // Crossing from the icon to the second field keeps the pointer on the same control.
        const bool overSecondary = secondaryBounds().contains(event.posOnForm);
        if (overSecondary != m_overSecondary)
        {
            m_overSecondary = overSecondary;
            Tooltip::hoveredZoneChanged();
        }
    }

    bool DocumentTile::overTextAnswer(OverTextAnswer& answer)
    {
        if (isTextHovered() || (!storage()
            && (!m_metadata || m_metadata->caption == DocumentMetadata::Caption::Unread)))
        {
            return Base::overTextAnswer(answer);
        }
        const FloatRect bounds = secondaryBounds();
        if (bounds.empty() || !bounds.contains(form().mousePos()))
        {
            return Base::overTextAnswer(answer);
        }

        const FormContext& context = formContext();
        const Text text = storage()
            ? Text{ ColoredText{ InkGrade::Muted, storage()->directory().wstring() } }
            : Text{ ColoredText{ InkGrade::Muted, m_metadata->secondLine } };
        if (!textEngine().isTextTrimmed(context, text, bounds.dimensions(), false))
        {
            return false;
        }
        const ScaledSize drawn = textEngine().measureText(context, text, bounds.dimensions(), false, false);
        answer.text = text;
        answer.textAnchor = HorizontalTextAnchor::Left;
        answer.anchorRect = FloatRect::FromDimensions(
            anchoredOrigin(bounds, drawn, { VerticalTextAnchor::Center, answer.textAnchor }),
            { bounds.width(), drawn.y });
        return true;
    }

    void DocumentTile::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_list && event.placement != FormPlacement::OverText)
        {
            m_list->addTooltip(*this, event.text);
        }
        Base::nestedAdjustTooltip(event);
    }

    void DocumentTile::initializeLayout()
    {
        applyItemLayout(layoutFor(k_defaultDocumentListViewMode).item);
    }

    void DocumentTile::applyItemLayout(const DocumentItemLayout& layout)
    {
        m_layout = &layout;
        const bool wrapped = usesPreviewSurface();
        applyButtonLayout(layout.buttonViewMode, layout.iconSize, layout.indicator);
        const bool list = layout.caption == DocumentCaption::SingleLine;
        setPadding(4.0f, list ? 8.0f : 4.0f);
        setVerticalAlign(list ? VerticalAlign::Top : VerticalAlign::Fill);
        setPreferredWidth(layout.preferredWidth);
        setWordWrap(wrapped ? WordWrap::Yes : WordWrap::No);
        setHorizontalTextAnchor(wrapped ? HorizontalTextAnchor::Center : HorizontalTextAnchor::Left);
        setTextFormat(TextFormat{ wrapped ? TextAlign::Center : TextAlign::Left });
        invalidateTooltip();
    }

    DocumentTile::TextRegions DocumentTile::textRegions(AdjustTextRectEvent& event) const
    {
        Base::adjustTextRect(event);
        TextRegions result{ .name = event.textBounds };
        if (m_layout->caption == DocumentCaption::Description)
        {
            result.secondary = result.name;
            result.secondary.top = result.name.center().y;
            result.name.bottom = result.secondary.top;
        }
        else if (m_layout->caption == DocumentCaption::Columns)
        {
            const float gap = event.scale(12.0f);
            const float nameWidth = event.scale(110.0f);
            const float lastWidth = event.scale(storage() ? 84.0f : 116.0f);
            const float modifiedWidth = event.scale(176.0f);
            if (storage())
            {
                if (result.name.width() >= nameWidth + gap + lastWidth)
                {
                    result.last = result.name;
                    result.last.left = result.last.right - lastWidth;
                    result.name.right = result.last.left - gap;
                    if (result.name.width() >= 2.0f * nameWidth + gap)
                    {
                        result.secondary = result.name;
                        result.secondary.left += std::max(nameWidth, result.name.width() * 0.4f) + gap;
                        result.name.right = result.secondary.left - gap;
                    }
                }
            }
            else if (result.name.width() >= nameWidth + gap + modifiedWidth)
            {
                if (result.name.width() >= nameWidth + modifiedWidth + lastWidth + 2.0f * gap)
                {
                    result.last = result.name;
                    result.last.left = result.last.right - lastWidth;
                    result.name.right = result.last.left - gap;
                }
                result.secondary = result.name;
                result.secondary.left = result.secondary.right - modifiedWidth;
                result.name.right = result.secondary.left - gap;
            }
        }
        return result;
    }

    void DocumentTile::drawFields(PaintEvent& event, const TextRegions& regions, const bool header) const
    {
        constexpr HorizontalTextAnchor left = HorizontalTextAnchor::Left;
        constexpr HorizontalTextAnchor right = HorizontalTextAnchor::Right;
        if (header)
        {
            drawField(event, regions.name, L"Name", left, InkGrade::Strong);
            drawField(event, regions.secondary, storage() ? L"Location" : L"Modified (UTC)", left, InkGrade::Strong);
            drawField(event, regions.last, storage() ? L"Read-only" : L"Size (bytes)", right, InkGrade::Strong);
            return;
        }
        if (const DocumentsFolder* source = storage())
        {
            drawField(event, regions.secondary, source->directory().wstring(), left, InkGrade::Muted);
            drawField(event, regions.last, source->readOnly() ? L"Yes" : L"No", right, InkGrade::Muted);
            return;
        }
        if (!m_metadata)
        {
            return;
        }
        const DocumentMetadata& data = *m_metadata;
        if (m_layout->caption == DocumentCaption::Description)
        {
            drawField(event, regions.secondary, data.secondLine, left, InkGrade::Muted);
            return;
        }
        drawField(event, regions.secondary, data.modified, left, InkGrade::Muted);
        drawField(event, regions.last, data.size, right, InkGrade::Muted);
    }

    void drawStorageIcon(DrawIconEvent& event)
    {
        const FloatRect rect = event.iconRect();
        const float size = std::min(rect.width(), rect.height());
        const FloatPoint center = rect.center();
        const FloatRect folder = {
            center.x - size * 0.43f,
            center.y - size * 0.35f,
            center.x + size * 0.43f,
            center.y + size * 0.32f
        };
        Graphics::PixelPath outline;
        Icons::FolderIcon::addOutline(outline, folder);
        event.canvas().fillPath(outline, event.inkRgb(InkWell::Orange));
    }

    // DocumentsRebuiltEvent

    DocumentsRebuiltEvent::DocumentsRebuiltEvent(IDocumentTiles& tiles)
        :
        tiles{ tiles }
    {
    }

    DocumentListHeader::DocumentListHeader(const CreateParams& params, IDocumentTiles& items)
        :
        Label{ params, Text{ L"Name" }, Padding{ 0.0f, 5.0f }, WordWrap::No },
        m_items{ items }
    {
        m_modeChanged = items.view().connectEvent([this](DocumentListViewModeChangeEvent&) {
            updateVisibility();
        });
        m_rebuilt = items.view().connectEvent([this](DocumentsRebuiltEvent&) {
            updateVisibility();
        });
        updateVisibility();
    }

    void DocumentListHeader::updateVisibility()
    {
        setVisible(m_items.listViewMode() == DocumentListViewMode::Details && !m_items.tiles().empty());
    }

    void DocumentListHeader::paintOwnText(PaintEvent& event)
    {
        const DocumentTile* item = columnSample(m_items);
        if (!item)
        {
            return;
        }
        FloatRect bounds = item->boundsInForm();
        bounds.offset(event.controlBounds().left - boundsInForm().left, 0.0f);
        bounds.top = event.controlBounds().top;
        bounds.bottom = event.controlBounds().bottom;
        AdjustTextRectEvent text{ formContext(), *item, bounds };
        item->drawFields(event, item->textRegions(text), true);
    }


    class DocumentsListBase::MetadataReader
    {
    public:
        struct Entry
        {
            std::size_t index{};
            std::filesystem::path path{};
            DocumentMetadata data{};
            bool readDescription{};
            bool readDetails{};
            bool subfolder{};
        };
        using Entries = std::vector<Entry>;
    public:
        MetadataReader(Entries jobs, DocumentDescriptionReader reader, DocumentListViewMode mode);
        [[nodiscard]] Entries takeReady();
        [[nodiscard]] bool finished() const;
        void cancelUnless(DocumentListViewMode mode);
    private:
        static void read(Entry&, const DocumentDescriptionReader&);
    private:
        std::mutex m_mutex{};
        Entries m_ready{};
        const DocumentListViewMode m_mode;
        std::atomic<bool> m_finished{};
        std::jthread m_worker;
    };

    DocumentsListBase::MetadataReader::MetadataReader(Entries jobs,
        DocumentDescriptionReader reader, const DocumentListViewMode mode)
        :
        m_mode{ mode },
        m_worker{ [this, jobs = std::move(jobs), reader = std::move(reader)](
            const std::stop_token stop) mutable {
            for (Entry& entry : jobs)
            {
                if (stop.stop_requested())
                {
                    break;
                }
                read(entry, reader);
                const std::lock_guard lock{ m_mutex };
                m_ready.push_back(std::move(entry));
            }
            m_finished = true;
        } }
    {
    }

    DocumentsListBase::MetadataReader::Entries DocumentsListBase::MetadataReader::takeReady()
    {
        const std::lock_guard lock{ m_mutex };
        return std::exchange(m_ready, {});
    }

    bool DocumentsListBase::MetadataReader::finished() const
    {
        return m_finished;
    }

    void DocumentsListBase::MetadataReader::cancelUnless(const DocumentListViewMode mode)
    {
        if (mode != m_mode)
        {
            m_worker.request_stop();
        }
    }

    void DocumentsListBase::MetadataReader::read(Entry& entry,
        const DocumentDescriptionReader& reader)
    {
        DocumentMetadata& data = entry.data;
        if (entry.subfolder)
        {
            data.secondLine = L"Folder";
            data.caption = DocumentMetadata::Caption::Description;
        }
        else if (entry.readDescription && reader)
        {
            try
            {
                data.secondLine = reader(entry.path, data.descriptionError);
            }
            catch (const std::system_error& error)
            {
                data.descriptionError = error.code();
            }
            catch (const std::exception&)
            {
                data.descriptionError = std::make_error_code(std::errc::io_error);
            }
        }
        if (entry.readDetails || (!data.detailsReady && data.secondLine.empty()))
        {
            if (!entry.subfolder)
            {
                const std::uintmax_t bytes = std::filesystem::file_size(entry.path, data.sizeError);
                data.size = data.sizeError ? L"-" : std::to_wstring(bytes);
            }
            const std::filesystem::file_time_type modified =
                std::filesystem::last_write_time(entry.path, data.timeError);
            data.modified = data.timeError ? L"-"
                : std::format(L"{:%F %T}", std::chrono::floor<std::chrono::seconds>(modified));
            data.detailsReady = true;
        }
        if (entry.readDescription)
        {
            if (data.secondLine.empty())
            {
                data.secondLine = fileSummary(data);
                data.caption = DocumentMetadata::Caption::FileInfo;
            }
            else
            {
                data.caption = DocumentMetadata::Caption::Description;
            }
        }
    }

    void DocumentsListBase::StopReader::operator()(MetadataReader* reader) const
    {
        delete reader;
    }

    DocumentsListBase::~DocumentsListBase()
    {
        m_folder.listeners().erase(this);
    }

    void DocumentsListBase::initializeTiles(StackPanel* group)
    {
        m_tileGroup = group;
        m_folder.listeners().insert(this);
        rebuild();
    }

    StackPanelBase& DocumentsListBase::itemPanel()
    {
        if (m_tileGroup)
            return *m_tileGroup;
        return *this;
    }

    void DocumentsListBase::setListViewMode(const DocumentListViewMode mode)
    {
        m_editFinished = {};
        m_editedTileGone = {};
        m_pendingMode.reset();
        if (m_listViewMode == mode)
        {
            return;
        }
        const DocumentTiles items = tiles();
        if (m_changingMode)
        {
            m_pendingMode = mode;
            return;
        }
        if (InPlaceEdit::isRunning())
        {
            for (DocumentTile* tile : items)
            {
                if (InPlaceEdit::isEditing(*tile))
                {
                    m_pendingMode = mode;
                    // Rebuilding the list can remove the tile before the editor closes.
                    const auto resume = [this](Event&) {
                        m_changeTimer.start(MilliSeconds{ 0u });
                    };
                    m_editFinished = tile->onEditFinished(resume);
                    m_editedTileGone = tile->onDestroy(resume);
                    return;
                }
            }
        }

        rememberPosition(items, mode);
        {
            const ScopedPushPop<bool> changingMode{ m_changingMode, true };
            m_listViewMode = mode;
            applyLayout();
            emitEvent<DocumentListViewModeChangeEvent>(*this);
        }
        if (m_pendingMode)
        {
            m_changeTimer.start(MilliSeconds{ 0u });
        }
    }

    DocumentTiles DocumentsListBase::tiles()
    {
        DocumentTiles result{};
        for (DocumentTile& tile : itemPanel().controlsAs<DocumentTile>())
        {
            result.push_back(&tile);
        }
        return result;
    }

    DocumentTile* DocumentsListBase::tileByFileName(const std::wstring_view fileName)
    {
        for (DocumentTile& tile : itemPanel().controlsAs<DocumentTile>())
        {
            if (tile.fileName() == fileName)
                return &tile;
        }
        return nullptr;
    }

    void DocumentsListBase::selectFileNameAfterRebuild(const std::wstring_view fileName)
    {
        m_fileNameToSelect = fileName;
    }

    DocumentTile* DocumentsListBase::currentTile() const
    {
        return static_cast<DocumentTile*>(currentItem());
    }

    std::wstring DocumentsListBase::currentFileName() const
    {
        if (const DocumentTile* tile = currentTile())
            return tile->fileName();
        return {};
    }

    void DocumentsListBase::setCurrentFileName(const std::wstring_view fileName)
    {
        if (DocumentTile* tile = tileByFileName(fileName))
            setCurrentItem(*tile);
    }

    void DocumentsListBase::rebuild()
    {
        std::set<std::wstring> selectedNames;
        std::wstring fileName = std::exchange(m_fileNameToSelect, {});
        if (fileName.empty())
        {
            fileName = currentFileName();
            for (const Control* item : selection())
            {
                selectedNames.insert(static_cast<const DocumentTile&>(*item).fileName());
            }
        }

        m_readTimer.stop();
        m_reader.reset();
        if (m_tileGroup)
            m_tileGroup->clearControls();
        else
            clearControls();
        populate();
        applyLayout();
        setCurrentFileName(fileName);
        if (selectedNames.size() > 1)
        {
            std::vector<Control*> selectedItems;
            for (DocumentTile* tile : tiles())
            {
                if (selectedNames.contains(tile->fileName()))
                {
                    selectedItems.push_back(tile);
                }
            }
            setSelection(selectedItems);
        }
        emitEvent<DocumentsRebuiltEvent>(*this);
    }

    void DocumentsListBase::populate()
    {
        if (m_storages)
        {
            for (const StorageTile& storage : *m_storages)
            {
                connectTile(addTile(
                    DocumentTileData{ storage.folder, std::filesystem::path{ storage.id }, true },
                    Text{ storage.folder->name() }
                ));
            }
            return;
        }

        for (const std::filesystem::path& path : m_folder.subfolders())
        {
            connectTile(addTile(
                DocumentTileData{ .folder = &m_folder, .path = path, .subfolder = true },
                Text{ path.filename().wstring() }
            ));
        }
        for (const std::filesystem::path& path : m_folder.files())
        {
            connectTile(addFileTile(DocumentTileData{ &m_folder, path }, Text{ path.stem().wstring() }));
        }
    }

    DocumentTile& DocumentsListBase::addTile(const DocumentTileData& data, const Text& name)
    {
        if (m_tileGroup)
            return m_tileGroup->add<DocumentTile>(data, IndicatorStyle::Check, name);
        return add<DocumentTile>(data, IndicatorStyle::Check, name);
    }

    DocumentTile& DocumentsListBase::addFileTile(const DocumentTileData& data, const Text& name)
    {
        return addTile(data, name);
    }

    void DocumentsListBase::connectTile(DocumentTile& tile)
    {
        if (!tile.storage() && m_editDocument)
        {
            tile.onAcceptEdit([this, &tile](AcceptEditEvent& event) {
                m_editDocument(tile, event);
            });
        }
        if (m_tileMenu)
        {
            tile.onContextPopup([this, &tile](ContextPopupEvent& event) {
                m_tileMenu(tile, event);
            });
        }
    }

    void DocumentsListBase::applyLayout()
    {
        const DocumentListLayout& layout = layoutFor(m_listViewMode);
        StackPanelBase& panel = itemPanel();
        panel.setOrientation(layout.orientation);
        panel.setHorizontalAlign(m_listViewMode == DocumentListViewMode::List
            ? HorizontalAlign::Left : HorizontalAlign::Fill);
        panel.setItemSizing(layout.sizing);
        panel.setLaneSize(layout.laneSize);
        panel.setSpacing(layout.spacing);
        const DocumentTiles items = tiles();
        m_descriptionReader = items.empty() || items.front()->storage()
            ? DocumentDescriptionReader{} : items.front()->folder().descriptionReader();
        for (DocumentTile* item : items)
        {
            item->m_list = this;
            item->applyItemLayout(layout.item);
        }
        invalidateFormAlign();
        invalidate();
        readMetadata(items);
    }

    struct DocumentsListBase::TooltipFields
    {
        bool description;
        bool modified;
        bool size;
        bool location;
        bool access;
    };

    DocumentsListBase::TooltipFields DocumentsListBase::tooltipFields()
    {
        // A field belongs to every hint in the list even when a row repeats its value.
        const bool tilesView = m_listViewMode == DocumentListViewMode::Tiles;
        bool secondaryColumn = false;
        bool lastColumn = false;
        if (m_listViewMode == DocumentListViewMode::Details)
        {
            if (const DocumentTile* sample = columnSample(*this))
            {
                AdjustTextRectEvent bounds{ formContext(), *sample, sample->boundsInForm() };
                const DocumentTile::TextRegions regions = sample->textRegions(bounds);
                secondaryColumn = !regions.secondary.empty();
                lastColumn = !regions.last.empty();
            }
        }
        return {
            .description = m_descriptionReader && !tilesView,
            .modified = !secondaryColumn,
            .size = !lastColumn,
            .location = !tilesView && !secondaryColumn,
            .access = !lastColumn
        };
    }

    void DocumentsListBase::addTooltip(DocumentTile& item, Text& hint)
    {
        const TooltipFields fields = tooltipFields();
        if (const DocumentsFolder* storage = item.storage())
        {
            addStorageTooltip(*storage, hint, fields);
        }
        else
        {
            addFileTooltip(item, hint, fields);
        }
    }

    void DocumentsListBase::addStorageTooltip(const DocumentsFolder& storage, Text& hint,
        const TooltipFields& fields) const
    {
        if (fields.location)
        {
            hint << appContext().fileLink(storage.directory());
        }
        if (fields.access)
        {
            if (fields.location)
            {
                hint << k_endLine;
            }
            hint << (storage.readOnly() ? L"Read-only" : L"Read-write");
        }
    }

    void DocumentsListBase::addFileTooltip(DocumentTile& item, Text& hint, const TooltipFields& fields)
    {
        const DocumentMetadata* data = item.m_metadata.get();
        if (!data || !data->detailsReady || data->caption == DocumentMetadata::Caption::Unread)
        {
            // The active batch checks for new requests when it finishes.
            if (!item.m_tooltipRequested && (fields.description || fields.modified || fields.size))
            {
                item.m_tooltipRequested = true;
                if (!m_reader)
                {
                    readMetadata(tiles());
                }
            }
            return;
        }
        if (item.isSubfolder())
        {
            hint << appContext().fileLink(item.path());
            if (fields.modified)
            {
                hint << k_endLine << (data->timeError ? errorDescription(data->timeError) : data->modified + L" UTC");
            }
            return;
        }
        if (fields.description && !data->descriptionError)
        {
            if (data->caption == DocumentMetadata::Caption::Description)
            {
                hint << data->secondLine;
            }
            else
            {
                hint << L"No description";
            }
        }
        // In Details the size column disappears first. A hidden time always hides the size too.
        if (fields.size && (!data->sizeError || (fields.modified && !data->timeError)))
        {
            if (!hint.empty())
            {
                hint << k_endLine;
            }
            hint << (fields.modified ? fileSummary(*data) : data->size + L" bytes");
        }
        const auto report = [&](const wchar_t* operation, const std::error_code& error) {
            if (error)
            {
                if (!hint.empty())
                {
                    hint << k_endLine;
                }
                hint << Icons::messageText(MessageIcon::Error, operation)
                    << appContext().fileLink(item.path()) << L". " << errorDescription(error);
            }
        };
        report(L"Could not read the description of ", data->descriptionError);
        report(L"Could not read the size of ", data->sizeError);
        report(L"Could not read the modification time of ", data->timeError);
    }

    void DocumentsListBase::readMetadata(const DocumentTiles& items)
    {
        const bool tilesView = m_listViewMode == DocumentListViewMode::Tiles;
        if (items.empty())
        {
            return;
        }
        if (m_reader)
        {
            // Let the active file operation finish off the UI thread before scheduling the new fields.
            m_reader->cancelUnless(m_listViewMode);
            return;
        }
        MetadataReader::Entries jobs;
        for (std::size_t index = 0; index < items.size(); ++index)
        {
            const DocumentTile& item = *items[index];
            if (item.storage())
            {
                continue;
            }
            const DocumentMetadata* data = item.m_metadata.get();
            const bool readDetails = (m_listViewMode == DocumentListViewMode::Details || item.m_tooltipRequested)
                && (!data || !data->detailsReady);
            const bool readDescription = (tilesView || item.m_tooltipRequested)
                && (!data || data->caption == DocumentMetadata::Caption::Unread);
            if (!readDetails && !readDescription)
            {
                continue;
            }
            jobs.push_back({ index, item.path(), data ? *data : DocumentMetadata{},
                readDescription || !m_descriptionReader, readDetails, item.isSubfolder() });
        }
        if (jobs.empty())
        {
            return;
        }
        if (const DocumentTile* current = currentTile())
        {
            const auto first = std::ranges::find(jobs, current->path(), &MetadataReader::Entry::path);
            if (first != jobs.end())
            {
                std::rotate(jobs.begin(), first, jobs.end());
            }
        }
        m_reader.reset(new MetadataReader{ std::move(jobs), m_descriptionReader, m_listViewMode });
        m_readTimer.start(MilliSeconds{ 16u });
    }

    void DocumentsListBase::collectMetadata()
    {
        if (!m_reader)
        {
            return;
        }
        const bool finished = m_reader->finished();
        MetadataReader::Entries ready = m_reader->takeReady();
        if (!ready.empty())
        {
            const DocumentTiles items = tiles();
            for (MetadataReader::Entry& entry : ready)
            {
                if (entry.index < items.size() && items[entry.index]->path() == entry.path)
                {
                    DocumentTile& item = *items[entry.index];
                    item.m_metadata = std::make_unique<DocumentMetadata>(std::move(entry.data));
                    item.invalidateTooltip();
                    item.invalidate();
                    if (item.m_overSecondary && Input::hoveredControl() == &item)
                    {
                        Tooltip::hoveredZoneChanged();
                    }
                }
            }
        }
        if (!finished)
        {
            m_readTimer.start(MilliSeconds{ 32u });
        }
        else
        {
            m_reader.reset();
            readMetadata(tiles());
        }
    }

    void DocumentsListBase::rememberPosition(const DocumentTiles& items, const DocumentListViewMode next)
    {
        Control* viewport = parent();
        if (!viewport || !itemPanel().visible() || !form().contentAligned())
        {
            return;
        }
        const std::optional<FloatPoint> position = viewport->scrollPosition();
        if (!position)
        {
            return;
        }
        const bool horizontal = m_listViewMode == DocumentListViewMode::List;
        const bool changeAxis = horizontal != (next == DocumentListViewMode::List);
        const FloatRect clip = viewport->viewPort(form());
        DocumentTile* current = currentTile();
        const bool currentVisible = current && !FloatRect::intersection(current->boundsInForm(), clip).empty();
        if ((horizontal ? position->x : position->y) == 0.0f)
        {
            // A whole folder can fit across the window but take several pages in Details.
            if (changeAxis && currentVisible)
            {
                current->scrollIntoViewOnAlign();
            }
            return;
        }
        const DocumentTile* anchor = currentVisible ? current : nullptr;
        if (!anchor)
        {
            for (const DocumentTile* item : items)
            {
                if (!FloatRect::intersection(item->boundsInForm(), clip).empty())
                {
                    anchor = item;
                    break;
                }
            }
        }
        if (anchor)
        {
            m_anchorName = anchor->fileName();
            m_anchorOffset = changeAxis ? 0.0f : anchor->boundsInForm().top - clip.top;
            if (!m_trackingPosition)
            {
                m_trackingPosition = true;
                m_aligned = form().onAligned([this](FormAlignedEvent&) {
                    restorePosition();
                });
            }
        }
    }

    void DocumentsListBase::restorePosition()
    {
        if (m_anchorName.empty())
        {
            return;
        }
        const std::wstring name = std::exchange(m_anchorName, {});
        const DocumentTile* anchor = tileByFileName(name);
        Control* viewport = parent();
        if (anchor && viewport && itemPanel().visible())
        {
            if (std::optional<FloatPoint> position = viewport->scrollPosition())
            {
                const FloatRect clip = viewport->viewPort(form());
                if (m_listViewMode == DocumentListViewMode::List)
                {
                    position->x += anchor->boundsInForm().left - clip.left;
                    position->y = 0.0f;
                }
                else
                {
                    position->x = 0.0f;
                    position->y += anchor->boundsInForm().top - clip.top - m_anchorOffset;
                }
                viewport->setScrollPosition(*position);
            }
        }
    }
}
