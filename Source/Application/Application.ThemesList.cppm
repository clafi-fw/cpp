module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.App.ThemesList;

import ClaFi.App.ThemeIcon;
import ClaFi.Application.ThemesManager;

import ClaFi.Documents.Folder;
import ClaFi.Documents.List;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.Expander;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;
    using namespace Documents;

    // A tile that reads its theme from the document file. See Application
    export class ThemeTile : public DocumentTile
    {
    public:
        template<typename... Args>
            requires IsDocumentItemArgs<Args...>
        explicit ThemeTile(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"ThemeTile"; }
        [[nodiscard]] const AppTheme& theme() const { return m_userTheme.theme(); }
        [[nodiscard]] const UserTheme* userTheme() const { return &m_userTheme; }
    protected:
        void drawIcon(DrawIconEvent&) override;
        void paintSurface(PaintEvent&) override;
        void adjustChildPaint(AdjustPaintEvent&) override;
    private:
        const UserTheme m_userTheme;
        const ThemeIconColors m_iconColors;
    };

    // The theme files and storage folders as tiles. See Application
    export class ThemesList : public DocumentsListBase
    {
    public:
        template<typename... Args>
            requires IsDocumentListArgs<Args...>
        explicit ThemesList(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"ThemesList"; }
        // Expands the group so the named tile can be scrolled into view.
        void selectFileNameAfterRebuild(std::wstring_view) override;
        // The preview target or current tile supplies the theme. Other items give null.
        [[nodiscard]] const AppTheme* themeForPreview() const;
    protected:
        ThemeTile& addFileTile(const DocumentTileData&, const Text&) override;
    private:
        using ThemesGroup = ExpanderWith<StackPanel>;
    private:
        ThemesGroup& m_userGroup{ add<ThemesGroup>(
            HostProps{
                VerticalAlign::Top,
                ExpanderViewMode::Divider,
                HeaderText{ ColoredText{ InkGrade::Strong, showsStorages() ? L"Storages" : L"Additional Themes" } }
            },
            BodyProps{
                Padding{ 12.0f, 4.0f },
                PlaceholderText{ ColoredText{ InkGrade::Subtle, L"No items" } }
            }
        ) };
        StackPanel& m_userTiles{ m_userGroup.body() };
    };


    //-----------------------------------------------------------------------------


    constexpr float k_groupSpacing{ 8.0f };

    // ThemeTile

    template<typename ...Args>
        requires IsDocumentItemArgs<Args...>
    ThemeTile::ThemeTile(const CreateParams& params, Args&&... args)
        :
        DocumentTile{ params, std::forward<Args>(args)... },
        m_userTheme{ path(), folder() },
        m_iconColors{ m_userTheme.theme() }
    {
    }

    // ThemesList

    template<typename... Args>
        requires IsDocumentListArgs<Args...>
    ThemesList::ThemesList(const CreateParams& params, Args&&... args)
        :
        DocumentsListBase{
            params,
            // The storage to read and watch for changes.
            *REQUIRE_PROPERTY(DocumentStorageView).folder,
            Orientation::Vertical,
            Spacing{ k_groupSpacing },
            // **What a list of themes is for is picking one**, so a stated selection mode is what
            // makes it more than that. Said ahead of the caller's own props, which are read
            // after these and stand in their place - see Props::get.
            SelectionMode::None,
            ItemPreviewMode::CurrentItem,
            ItemDragMode::SelectByRectangle,
            std::forward<Args>(args)...
        }
    {
        const auto arrangeGroup = [this]() {
            const bool columns = listViewMode() == DocumentListViewMode::List;
            StackView::setOrientation(columns ? Orientation::Horizontal : Orientation::Vertical);
            m_userGroup.setVerticalAlign(columns ? VerticalAlign::Fill : VerticalAlign::Top);
        };
        arrangeGroup();
        onListViewModeChange([arrangeGroup](DocumentListViewModeChangeEvent&) {
            arrangeGroup();
        });
        onCanFocusItem([this](CanFocusItemEvent& event) {
            event.canFocus = event.item.parent() == &m_userTiles;
        });
        onCanSelectItem([this](CanSelectItemEvent& event) {
            event.canSelect = event.item.parent() == &m_userTiles;
        });

        initializeTiles(&m_userTiles);
    }
}
