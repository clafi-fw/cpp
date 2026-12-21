module Themes_App.PreviewPanel;

import Themes_App.Consts;
import Themes_App.PageKinds;
import Themes_App.PreviewPage;
import Themes_App.PreviewPageBase;
import Themes_App.Previews;
import Themes_App.StyleStatesPreview;

import ClaFi.Application.ThemesManager_Elements;

import ClaFi.Controls.Label;
import ClaFi.Controls.MessageBar;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;

import ClaFi.Icons.Eye;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    void PreviewPanel::showPage(const NodePreview& preview)
    {
        PreviewPageBase*& page = m_cachedPages[static_cast<std::size_t>(preview.page)];
        if (!page)
        {
            page = &addPreviewPage(m_pageControl, preview.page);
        }
        m_pageControl.setCurrentItem(page);
        if (m_styleName != preview.styleName)
        {
            m_styleName = preview.styleName;
            updatePreviewTheme();
            invalidate();
        }
        m_titleLabel.text() = makePreviewTitle(
            m_styleName.empty() ? page->previewSubtitle() : m_styleName);
    }

    void PreviewPanel::setTheme(const AppTheme* theme, const ColorMode mode)
    {
        m_theme = theme;
        m_colorMode = mode;
        updatePreviewTheme();
    }

    void PreviewPanel::setSizesNoteVisible(const bool value)
    {
        m_sizesNote.setVisible(value);
    }

    void PreviewPanel::adjustPaint(AdjustPaintEvent& event)
    {
        Panel::adjustPaint(event);
        if (!m_theme)
        {
            return;
        }
        event.resetTheme(*m_theme, m_bakedColors);
        event.setSurfaceHsl(m_dialogRestingColors.surface);
        if (m_hasRestingDialogTextRule)
        {
            event.setTextHsl(m_dialogRestingColors.ink);
        }
    }

    void PreviewPanel::updatePreviewTheme()
    {
        if (!m_theme)
        {
            return;
        }
        const ElementTable& elements = appContext().elements();
        m_bakedColors = bake(*m_theme, m_colorMode, elements);
        m_dialogRestingColors = restingColors(*m_theme, Elements::Dialog.token, m_colorMode);
        const BakedElementRules& dialog = m_bakedColors.rules.of(indices().dialog);
        m_hasRestingDialogTextRule = dialog.firstRestingRule(PaintChannel::Text) != nullptr;
        if (m_styleName.empty())
        {
            return;
        }

        m_bakedColors.rules.bind(elements.indexOf(k_stylePreview), m_theme->styles,
            m_theme->colors, m_styleName);
        auto& samples = static_cast<StyleStatesPreview&>(
            *m_cachedPages[static_cast<std::size_t>(PreviewPage::StyleStates)]);
        samples.showStyle(*m_theme, m_styleName, m_colorMode);
    }

    // The second paragraph is indented past the icon, so every line of it stands under the name.
    Text PreviewPanel::makePreviewTitle(const std::wstring_view subtitle)
    {
        Text title{
            InTextIcon{ k_titleIconSize, k_titleIconSize, Icons::Eye::draw },
            Space{ k_titleIconGap },
            StyledText{ TextStyles::SubTitle, L"Live preview" }
        };
        title << k_endLine << TextIndent{ k_titleIconSize + k_titleIconGap };
        title << StyledText{ TextStyles::SubBody, ColoredText{ InkGrade::Muted, subtitle } };
        return title;
    }
}
