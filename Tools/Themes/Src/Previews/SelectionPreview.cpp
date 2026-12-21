module Themes_App.SelectionPreview;

import Themes_App.FishIcon;
import Themes_App.PreviewPageBase;

import ClaFi.Controls.Button;
import ClaFi.Controls.SearchBox;
import ClaFi.Controls.StackView;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    SelectionPreview::SelectionPreview(const CreateParams& params)
        :
        PreviewPageBase{ params }
    {
        const std::array<Control*, 1> selectedTiles{ &m_pikeTile };
        m_tiles.setSelection(selectedTiles);
        m_searchBox.onSearch([this](SearchEvent& event) {
            handleSearchRequest(event.request);
        });
        m_searchBox.setSearchText(L"pike");
    }

    // A Button dressed as a document tile is: the view picks the item a press focuses, and a
    // ToolButton's press focuses nothing.
    Button& SelectionPreview::addTile(StackView& tiles, const std::wstring_view name)
    {
        return tiles.add<Button>(
            Text{ name },
            Elements::ToolButton,
            ShowSelectionOnSurface::Yes,
            IndicatorVisibility::Hover,
            IndicatorPlacement::OverlayTopLeft,
            ButtonLayout::IconTopCenter,
            IconSize{ 28.0f },
            HorizontalTextAnchor::Center,
            TextFormat{ TextAlign::Center },
            MinSize{ k_tileWidth, 0.0f },
            Control::OnDrawIcon{ FishIcon::draw }
        );
    }

    void SelectionPreview::handleSearchRequest(const SearchRequest request)
    {
        m_searchBox.handlePhraseSearch(request, m_searcher, m_passage, &m_passageMatches, &m_passage);
        m_searchBox.setMatchStatus(&m_passageMatches);
    }
}
