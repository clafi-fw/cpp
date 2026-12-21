export module Themes_App.PreviewPanel;

import Themes_App.PreviewPage;
import Themes_App.PreviewPageBase;

import ClaFi.Application.ThemesManager_Elements;

import ClaFi.Controls.Label;
import ClaFi.Controls.MessageBar;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;

import ClaFi.Icons.SideBar;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // The preview beside a page: one page of controls at a time, each built when first shown.
    export class PreviewPanel : public Panel
    {
    public:
        template<typename... Args>
        explicit PreviewPanel(const CreateParams&, Args&&...);
    public:
        void showPage(const NodePreview&);
        void setTheme(const AppTheme*, ColorMode);
        // Shows or hides the note that this preview leaves sizes out.
        void setSizesNoteVisible(bool);
    protected:
        void adjustPaint(AdjustPaintEvent&) override;
    private:
        using PreviewPageCache = std::array<PreviewPageBase*, k_previewPageCount>;
    private:
        void updatePreviewTheme();
        [[nodiscard]] static Text makePreviewTitle(std::wstring_view subtitle);
    private:
        // A stated width: a page switch leaves the page beside the panel where it is.
        static constexpr float k_width = 240.0f;

        // The previewed theme can lag behind the selected tile until its preview delay elapses.
        const AppTheme* m_theme{ nullptr };
        ColorMode m_colorMode{ ColorMode::Dark };
        BakedColors m_bakedColors{};
        RestingColors m_dialogRestingColors{};
        bool m_hasRestingDialogTextRule{};
        std::wstring m_styleName{};
        PreviewPageCache m_cachedPages{}; // one instance per preview page

        StackPanel& m_previewHeader{ createTopBar<StackPanel>(
            Orientation::Vertical,
            Padding{ 12.0f, 8.0f },
            Spacing{ 8.0f }
        ) };

        Label& m_titleLabel{ m_previewHeader.add<Label>() };

        MessageBar& m_sizesNote{ m_previewHeader.add<MessageBar>() };

        // A page taller than the window scrolls, and loses the bar's width while it does.
        ScrollBox& m_previewScrollBox{ createBody<ScrollBox>(
            ScrollBars::Auto
        ) };

        PageControl& m_pageControl{ m_previewScrollBox.createBody<PageControl>() };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    PreviewPanel::PreviewPanel(const CreateParams& params, Args&&... args)
        :
        Panel{
            params,
            // The preference states the width the bounds pin: a side bar's width is otherwise its
            // content's answer, and a text wrapped at a share of it is measured at the whole.
            // See Item-Containers
            PreferredSize{ k_width, 0.0f },
            FixedWidth{ k_width },
            std::forward<Args>(args)...
        }
    {
        m_sizesNote.setMessage(MessageIcon::Information, Text{
            L"This preview shows colors only. To see sizes, turn on ",
            InTextIcon{ 16.0f, 16.0f, Icons::SideBar::drawPanelIcon },
            L" Preview in application."
        });
        m_sizesNote.hide();
    }
}
