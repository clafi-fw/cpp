module ClaFi.App.ThemesList;

import ClaFi.App.ThemeIcon;
import ClaFi.Application.ThemesManager;

import ClaFi.Documents.Folder;
import ClaFi.Documents.List;

import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.Expander;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;
    using namespace Documents;

    // ThemeTile

    void ThemeTile::drawIcon(DrawIconEvent& event)
    {
        if (!usesPreviewSurface())
        {
            drawThemeIcon(event, m_iconColors);
            return;
        }
        drawThemeIconOnly(event.canvas(), event.iconRect(),
            m_iconColors.sample(colorModeOf(event.lightness()))
            );
    }

    void ThemeTile::paintSurface(PaintEvent& event)
    {
        if (!usesPreviewSurface())
        {
            DocumentTile::paintSurface(event);
            return;
        }
        const FloatRect rect = event.controlBounds();
        drawThemeBackground(event.canvas(), rect, event.scaleF(4.0f),
            m_iconColors.sample(colorModeOf(event.lightness())),
            event.scaledStrokeWidth(Thickness::Thin)
            );
        paintIconLayer(event);
    }

    // The mark stands on the title band paintSurface fills, not on the surface the tile's rules
    // arrive at and never paint - so it is told the band, and its fill, stroke and fade answer
    // to that. See AdjustPaintEvent::setSurfaceHsl
    void ThemeTile::adjustChildPaint(AdjustPaintEvent& event)
    {
        DocumentTile::adjustChildPaint(event);
        if (!usesPreviewSurface() || &event.control() != indicator())
        {
            return;
        }
        const ThemeSampleColors& sample = m_iconColors.sample(colorModeOf(event.lightness()));
        event.setSurfaceHsl(sample.titleHsl);
    }

    // ThemesList

    ThemesList::~ThemesList()
    {
        m_storage.folder->listeners().erase(this);
        m_userTiles.clearControls();
    }

    DocumentTiles ThemesList::tiles()
    {
        DocumentTiles result{};
        for (DocumentTile& tile : m_userTiles.controlsAs<DocumentTile>())
        {
            result.push_back(&tile);
        }
        return result;
    }

    DocumentTile* ThemesList::tileByFileName(const std::wstring_view fileName)
    {
        for (DocumentTile& tile : m_userTiles.controlsAs<DocumentTile>())
        {
            if (tile.fileName() == fileName)
            {
                return &tile;
            }
        }
        return nullptr;
    }

    void ThemesList::selectFileNameAfterRebuild(const std::wstring_view fileName)
    {
        m_fileNameToSelect = fileName;
        m_userGroup.header().setExpanded(true);
    }

    const AppTheme* ThemesList::previewedTheme() const
    {
        Control* item = previewItem();
        if (!item)
            item = currentItem();
        const auto* tile = static_cast<const DocumentTile*>(item);
        if (!tile || tile->storage() || tile->isSubfolder())
        {
            return nullptr;
        }
        return &static_cast<ThemeTile*>(item)->theme();
    }

    void ThemesList::rebuild()
    {
        if (m_fileNameToSelect.empty())
        {
            rememberSelection();
        }
        const std::wstring fileNameToStandOn = m_fileNameToSelect.empty()
            ? currentFileName()
            : m_fileNameToSelect;
        m_fileNameToSelect.clear();

        m_userTiles.clearControls();
        m_storageThemes.clear();

        if (m_storages)
        {
            for (const StorageTile& storage : *m_storages)
            {
                addStorageTile(m_userTiles, storage, m_tileMenu);
            }
        }
        else
        {
            addFolderTiles(m_userTiles, *m_storage.folder, m_editTheme, m_tileMenu);
            const FilePaths& files = m_storage.folder->files();
            m_storageThemes.reserve(files.size());
            for (const std::filesystem::path& path : files)
            {
                m_storageThemes.push_back(std::make_unique<UserTheme>(path, *m_storage.folder));
                addTile(m_userTiles, *m_storageThemes.back());
            }
        }

        finishRebuild(fileNameToStandOn);
    }

    ThemeTile& ThemesList::addTile(StackPanel& group, const UserTheme& theme)
    {
        ThemeTile& tile = group.add<ThemeTile>(
            DocumentTileData{ m_storage.folder, theme.path() },
            ThemeTileData{ &theme },
            IndicatorStyle::Check,
            Text{ theme.path().stem().wstring() }
        );
        if (m_editTheme)
        {
            tile.onAcceptEdit([this, &tile](AcceptEditEvent& event) {
                m_editTheme(tile, event);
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
