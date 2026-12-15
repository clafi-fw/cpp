module ClaFi.Documents.List;

import ClaFi.Documents.Folder;

import ClaFi.Icons.FolderIcon;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;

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
            Orientation orientation;
            ItemSizing sizing;
            LaneSize laneSize;
            float spacing;
            DocumentItemLayout item;
        };

        constexpr DocumentListLayout k_tiles{
            L"Tiles", Orientation::HorizontalWrap, ItemSizing::EqualFit, {}, 4.0f,
            { ButtonViewMode::TopCenterIcon, IconSize{ 102.4f, 64.0f },
                IndicatorPlacement::TopLeftIn, DocumentCaption::Wrapped }
        };
        constexpr DocumentListLayout k_list{
            L"List", Orientation::Vertical, ItemSizing::Natural, {}, 1.0f,
            { ButtonViewMode::LeftIcon, IconSize{ 18.0f },
                IndicatorPlacement::LeftCenter, DocumentCaption::SingleLine }
        };
        constexpr DocumentListLayout k_summary{
            L"Summary", Orientation::HorizontalWrap, ItemSizing::EqualFit, LaneSize{ 2 }, 4.0f,
            { ButtonViewMode::LeftIcon, IconSize{ 36.0f },
                IndicatorPlacement::LeftCenter, DocumentCaption::Description, 280.0f }
        };
        constexpr DocumentListLayout k_details{
            L"Details", Orientation::Vertical, ItemSizing::Natural, {}, 1.0f,
            { ButtonViewMode::LeftIcon, IconSize{ 18.0f },
                IndicatorPlacement::LeftCenter, DocumentCaption::Columns }
        };

        [[nodiscard]] const DocumentListLayout& layoutFor(const DocumentListViewMode mode)
        {
            switch (mode)
            {
                case DocumentListViewMode::Tiles:
                    return k_tiles;
                case DocumentListViewMode::List:
                    return k_list;
                case DocumentListViewMode::Summary:
                    return k_summary;
                case DocumentListViewMode::Details:
                    return k_details;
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

    DocumentTile::~DocumentTile() = default;

    std::wstring DocumentTile::fileName() const
    {
        return path().filename().wstring();
    }

    std::wstring DocumentTile::stem() const
    {
        return path().stem().wstring();
    }

    EditorMode DocumentTile::editorMode() const
    {
        return !storage() && folder().canWriteFile(path()) ? Base::editorMode() : EditorMode::None;
    }

    void DocumentTile::drawIcon(DrawIconEvent& event)
    {
        if (storage())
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

    void DocumentTile::adjustTextRect(AdjustTextRectEvent& event) const
    {
        event.textBounds = textRegions(event).name;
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

    FloatRect DocumentTile::descriptionBounds() const
    {
        if (m_layout->caption != DocumentCaption::Description || storage())
        {
            return {};
        }
        AdjustTextRectEvent bounds{ formContext(), *this, boundsInForm() };
        return textRegions(bounds).secondary;
    }

    void DocumentTile::mouseMove(MouseMoveEvent& event)
    {
        Base::mouseMove(event);
        // Crossing from the icon to the description keeps the pointer on the same control.
        const bool overDescription = descriptionBounds().contains(event.posOnForm);
        if (overDescription != m_overDescription)
        {
            m_overDescription = overDescription;
            Tooltip::hoveredZoneChanged();
        }
    }

    bool DocumentTile::overTextAnswer(OverTextAnswer& answer)
    {
        if (!m_metadata || !m_metadata->summaryReady || isTextHovered())
        {
            return Base::overTextAnswer(answer);
        }
        const FloatRect bounds = descriptionBounds();
        if (bounds.empty() || !bounds.contains(form().mousePos()))
        {
            return Base::overTextAnswer(answer);
        }

        const FormContext& context = formContext();
        const Text text{ ColoredText{ InkGrade::Muted, m_metadata->description } };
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
        const bool summary = m_layout->caption == DocumentCaption::Description;
        if (event.placement == FormPlacement::OverText || !m_metadata
            || (!summary && m_layout->caption != DocumentCaption::Columns))
        {
            Base::nestedAdjustTooltip(event);
            return;
        }
        const DocumentMetadata& data = *m_metadata;
        if (!summary && data.detailsReady)
        {
            event.text << fileSummary(data);
        }
        const auto report = [&](const wchar_t* operation, const std::error_code& error) {
            if (error)
            {
                if (!event.text.empty())
                {
                    event.text << k_endLine;
                }
                event.text << operation << appContext().fileLink(path()) << L". " << errorDescription(error);
            }
        };
        if (summary)
        {
            report(L"Could not read the description of ", data.descriptionError);
        }
        if (!summary || data.summaryReady)
        {
            report(L"Could not read the size of ", data.sizeError);
            report(L"Could not read the modification time of ", data.timeError);
        }
        Base::nestedAdjustTooltip(event);
    }

    void DocumentTile::initializeLayout()
    {
        applyItemLayout(k_tiles.item);
    }

    void DocumentTile::applyItemLayout(const DocumentItemLayout& layout)
    {
        m_layout = &layout;
        const bool wrapped = usesPreviewSurface();
        applyButtonLayout(layout.buttonViewMode, layout.iconSize, layout.indicator);
        setPadding(4.0f);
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
            drawField(event, regions.secondary, data.description, left, InkGrade::Muted);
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
        const DocumentTile* item = m_items.currentTile();
        if (!item)
        {
            const DocumentTiles items = m_items.tiles();
            if (items.empty())
            {
                return;
            }
            item = items.front();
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
        };
        using Entries = std::vector<Entry>;
    public:
        MetadataReader(Entries jobs, DocumentDescriptionReader reader, bool summary);
        [[nodiscard]] Entries takeReady();
        [[nodiscard]] bool finished() const;
        void cancelUnless(bool summary);
    private:
        static void read(Entry&, const DocumentDescriptionReader&, bool summary);
    private:
        std::mutex m_mutex{};
        Entries m_ready{};
        const bool m_summary;
        std::atomic<bool> m_finished{};
        std::jthread m_worker;
    };

    DocumentsListBase::MetadataReader::MetadataReader(Entries jobs,
        DocumentDescriptionReader reader, const bool summary)
        :
        m_summary{ summary },
        m_worker{ [this, jobs = std::move(jobs), reader = std::move(reader), summary](
            const std::stop_token stop) mutable {
            for (Entry& entry : jobs)
            {
                if (stop.stop_requested())
                {
                    break;
                }
                read(entry, reader, summary);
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

    void DocumentsListBase::MetadataReader::cancelUnless(const bool summary)
    {
        if (summary != m_summary)
        {
            m_worker.request_stop();
        }
    }

    void DocumentsListBase::MetadataReader::read(Entry& entry,
        const DocumentDescriptionReader& reader, const bool summary)
    {
        DocumentMetadata& data = entry.data;
        if (summary && reader)
        {
            try
            {
                data.description = reader(entry.path, data.descriptionError);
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
        if (!data.detailsReady && (!summary || data.description.empty()))
        {
            const std::uintmax_t bytes = std::filesystem::file_size(entry.path, data.sizeError);
            data.size = data.sizeError ? L"-" : std::to_wstring(bytes);
            const std::filesystem::file_time_type modified =
                std::filesystem::last_write_time(entry.path, data.timeError);
            data.modified = data.timeError ? L"-"
                : std::format(L"{:%F %T}", std::chrono::floor<std::chrono::seconds>(modified));
            data.detailsReady = true;
        }
        if (summary)
        {
            if (data.description.empty())
            {
                data.description = fileSummary(data);
            }
            data.summaryReady = true;
        }
    }

    void DocumentsListBase::StopReader::operator()(MetadataReader* reader) const
    {
        delete reader;
    }

    DocumentsListBase::~DocumentsListBase() = default;

    void DocumentsListBase::setListViewMode(const DocumentListViewMode mode)
    {
        m_pendingMode.reset();
        if (m_listViewMode == mode)
        {
            return;
        }
        const DocumentTiles items = tiles();
        if (m_changingMode || (InPlaceEdit::isRunning()
            && std::ranges::any_of(items, [](const DocumentTile* item) {
                return InPlaceEdit::isEditing(*item);
            })))
        {
            m_pendingMode = mode;
            m_changeTimer.start(MilliSeconds{ 30u });
            return;
        }

        rememberPosition(items);
        m_changingMode = true;
        m_listViewMode = mode;
        applyLayout();
        emitEvent<DocumentListViewModeChangeEvent>(*this);
        m_changingMode = false;
    }

    // Only a tile can be the current item - the list holds nothing else - so the cast holds.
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

    void DocumentsListBase::finishRebuild(const std::wstring_view fileName)
    {
        m_readTimer.stop();
        m_reader.reset();
        applyLayout();
        setCurrentFileName(fileName);
        emitEvent<DocumentsRebuiltEvent>(*this);
    }

    void DocumentsListBase::applyLayout()
    {
        const DocumentListLayout& layout = layoutFor(m_listViewMode);
        StackPanelBase& panel = itemPanel();
        panel.setOrientation(layout.orientation);
        panel.setItemSizing(layout.sizing);
        panel.setLaneSize(layout.laneSize);
        panel.setSpacing(layout.spacing);
        const DocumentTiles items = tiles();
        for (DocumentTile* item : items)
        {
            item->applyItemLayout(layout.item);
        }
        invalidateFormAlign();
        invalidate();
        readMetadata(items);
    }

    void DocumentsListBase::readMetadata(const DocumentTiles& items)
    {
        const bool summary = m_listViewMode == DocumentListViewMode::Summary;
        if (items.empty() || (!summary && m_listViewMode != DocumentListViewMode::Details))
        {
            return;
        }
        if (m_reader)
        {
            // Let the active file operation finish off the UI thread before scheduling the new fields.
            m_reader->cancelUnless(summary);
            return;
        }
        MetadataReader::Entries jobs;
        DocumentDescriptionReader reader{};
        for (std::size_t index = 0; index < items.size(); ++index)
        {
            const DocumentTile& item = *items[index];
            if (item.storage())
            {
                continue;
            }
            const DocumentMetadata* data = item.m_metadata.get();
            if (data && (summary ? data->summaryReady : data->detailsReady))
            {
                continue;
            }
            if (summary && jobs.empty())
            {
                reader = item.folder().descriptionReader();
            }
            jobs.push_back({ index, item.path(), data ? *data : DocumentMetadata{} });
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
        m_reader.reset(new MetadataReader{ std::move(jobs), std::move(reader), summary });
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
                    if (item.m_overDescription && Input::hoveredControl() == &item)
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

    void DocumentsListBase::rememberPosition(const DocumentTiles& items)
    {
        Control* viewport = parent();
        if (!viewport || !itemPanel().visible() || !form().contentAligned())
        {
            return;
        }
        const std::optional<FloatPoint> position = viewport->scrollPosition();
        if (!position || position->y == 0.0f)
        {
            return;
        }
        const FloatRect clip = viewport->viewPort(form());
        const DocumentTile* anchor{};
        for (const DocumentTile* item : items)
        {
            const FloatRect rect = item->boundsInForm();
            if (rect.bottom > clip.top && rect.top < clip.bottom)
            {
                if (!anchor || item == currentTile())
                {
                    anchor = item;
                }
            }
            if (rect.top >= clip.bottom || (anchor && anchor == currentTile()))
            {
                break;
            }
        }
        if (anchor)
        {
            m_anchorName = anchor->fileName();
            m_anchorOffset = anchor->boundsInForm().top - clip.top;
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
                position->y += anchor->boundsInForm().top - viewport->viewPort(form()).top - m_anchorOffset;
                viewport->setScrollPosition(*position);
            }
        }
    }

    DocumentsList::~DocumentsList()
    {
        m_folder.listeners().erase(this);
    }

    DocumentTiles DocumentsList::tiles()
    {
        DocumentTiles result{};
        for (DocumentTile& tile : controlsAs<DocumentTile>())
            result.push_back(&tile);
        return result;
    }

    DocumentTile* DocumentsList::tileByFileName(const std::wstring_view fileName)
    {
        for (DocumentTile& tile : controlsAs<DocumentTile>())
            if (tile.fileName() == fileName)
                return &tile;
        return nullptr;
    }

    void DocumentsList::selectFileNameAfterRebuild(const std::wstring_view fileName)
    {
        m_fileNameToSelect = fileName;
    }

    // **The file name is what the list comes back to**, not the tile: every tile here is taken down
    // and built again, and a document is the same document under the same name.
    void DocumentsList::rebuild()
    {
        const std::wstring fileNameToStandOn = m_fileNameToSelect.empty()
            ? currentFileName()
            : m_fileNameToSelect;
        m_fileNameToSelect.clear();

        clearControls();
        if (m_storages)
        {
            for (const StorageTile& storage : *m_storages)
            {
                addStorageTile(*this, storage, m_tileMenu);
            }
        }
        else
        {
            for (const std::filesystem::path& file : m_folder.files())
            {
                addTile(file);
            }
        }

        finishRebuild(fileNameToStandOn);
    }

    DocumentTile& DocumentsList::addTile(const std::filesystem::path& path)
    {
        DocumentTile& tile = add<DocumentTile>(
            DocumentTileData{ &m_folder, path },
            IndicatorStyle::Check,
            Text{ path.stem().wstring() }
        );
        if (m_editDocument)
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
        return tile;
    }
}
