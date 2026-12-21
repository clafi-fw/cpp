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

    void ThemesList::selectFileNameAfterRebuild(const std::wstring_view fileName)
    {
        DocumentsListBase::selectFileNameAfterRebuild(fileName);
        m_userGroup.header().setExpanded(true);
    }

    const AppTheme* ThemesList::themeForPreview() const
    {
        Control* item = previewTarget();
        if (!item)
            item = currentItem();
        const auto* tile = static_cast<const DocumentTile*>(item);
        if (!tile || tile->storage() || tile->isSubfolder())
        {
            return nullptr;
        }
        return &static_cast<ThemeTile*>(item)->theme();
    }

    ThemeTile& ThemesList::addFileTile(const DocumentTileData& data, const Text& name)
    {
        return m_userTiles.add<ThemeTile>(data, IndicatorStyle::Check, name);
    }
}
