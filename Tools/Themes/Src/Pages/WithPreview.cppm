export module Themes_App.WithPreview;

import Themes_App.Consts;
import Themes_App.PreviewPage;
import Themes_App.PreviewPanel;

import ClaFi.Application.ThemesManager;

import ClaFi.Documents.BasePage;

import ClaFi.Browser.Control;
import ClaFi.Browser.Settings;

import ClaFi.Controls.Button;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Divider;

import ClaFi.Icons.MoonIcon;
import ClaFi.Icons.SideBar;
import ClaFi.Icons.SunIcon;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export template<typename T>
        concept IsDocumentsPage = std::derived_from<T, Documents::DocumentsBasePage>;

    // A page with the preview beside it: its buttons on the right of the bar, and its panel.
    export template<IsDocumentsPage PageBase>
    class WithPreview : public PageBase
    {
    public:
        template<typename... Args>
        explicit WithPreview(const CreateParams& params, Args&&... args);
    public:
        [[nodiscard]] ThemesManager& themesManager() const { return m_themes; }
        void restoreViewState() override;
    protected:
        virtual void invalidatePreview();
        // Shows the page the node names, and the sizes note where the node edits sizes.
        void showPreview(const NodePreview&);
        virtual const AppTheme* selectedTheme() { return nullptr; }
        void visibilityChanged() override;
    private:
        [[nodiscard]] bool previewInApp() const;
        void refreshColorMode(AnimationMode = AnimationMode::On);
        // The note stands while the node edits sizes and the application is not previewing them.
        void refreshSizesNote();
    private:
        ThemesManager& m_themes;
        StackPanel& m_rightToolBar{ this->topPanel().template createRightBar<StackPanel>(
            Orientation::Horizontal,
            FocusScope::Yes,
            NavigationReach::Yes,
            MouseFocus::Self
        ) };

        bool m_showSizesNote{};

        ToolButton& m_darkModeButton{ m_rightToolBar.add<ToolButton>(
            ShowSelectionOnSurface::Yes,
            IconSize{ 20.0f },
            ButtonViewMode::IconOnly,
            Control::OnDrawIcon{ Icons::MoonIcon::draw },
            TooltipText{ L"Use dark mode" },
            Tag{ ColorMode::Dark }
        ) };

        ToolButton& m_lightModeButton{ m_rightToolBar.add<ToolButton>(
            ShowSelectionOnSurface::Yes,
            IconSize{ 20.0f },
            ButtonViewMode::IconOnly,
            Control::OnDrawIcon{ Icons::SunIcon::draw },
            TooltipText{ L"Use light mode" },
            Tag{ ColorMode::Light }
        ) };

        Divider& m_colorModeDivider{ m_rightToolBar.add<Divider>(
            Padding{ 4.0f }
        ) };
        ToolButton& m_previewInAppButton{ m_rightToolBar.add<ToolButton>(
            ShowSelectionOnSurface::Yes,
            IconSize{ 20.0f },
            ButtonViewMode::IconOnly,
            Control::OnDrawIcon{ Icons::SideBar::drawPanelIcon },
            TooltipText{ L"Preview in application" }
        ) };

        ToolButton& m_previewInSidebarButton{ m_rightToolBar.add<ToolButton>(
            ShowSelectionOnSurface::Yes,
            IconSize{ 20.0f },
            ButtonViewMode::IconOnly,
            Control::OnDrawIcon{ Icons::SideBar::drawRightBarIcon },
            TooltipText{ L"Preview in sidebar" }
        ) };

        PreviewPanel& m_previewPanel{ this->template createRightBar<PreviewPanel>(
            Elements::Page
        ) };

        ScopedEventConnection m_colorModeConnection{};
        ScopedEventConnection m_systemColorModeConnection{};
        ScopedEventConnection m_appMenuConnection{};
    };


    //-------------------------------------------------------------------------


    template<IsDocumentsPage PageBase>
    template<typename... Args>
    WithPreview<PageBase>::WithPreview(const CreateParams& params, Args&&... args)
        :
        PageBase{ params, std::forward<Args>(args)... },
        m_themes{ *Props::require<ThemesManager*>(args...) }
    {
        m_previewInAppButton.onClick([this](ClickEvent& event) {
            const bool inApp = !previewInApp();
            (this->settings().appConfig() / k_previewInAppAttrName).set(inApp);
            invalidatePreview();
            if (!inApp)
            {
                themesManager().restoreSelectedTheme();
            }
            refreshSizesNote();
            event.control->invalidateState();
        });
        m_previewInAppButton.onGetState([this](GetStateEvent& event) {
            event.state.selected = previewInApp();
        });

        m_previewInSidebarButton.onClick([this](ClickEvent& event) {
            m_previewPanel.toggleVisible();
            (this->tabConfig() / L"Preview").set(m_previewPanel.visible());
            event.control->invalidateState();
        });
        m_previewInSidebarButton.onGetState([this](GetStateEvent& event) {
            event.state.selected = m_previewPanel.visible();
        });

        for (ToolButton* button : { &m_darkModeButton, &m_lightModeButton })
        {
            button->onClick([this](ClickEvent& event) {
                themesManager().setColorMode(event.control->tag<ColorMode>() == ColorMode::Dark
                    ? ColorModeSetting::Dark
                    : ColorModeSetting::Light);
            });
            button->onGetState([this](GetStateEvent& event) {
                event.state.selected =
                    event.control.tag<ColorMode>() == themesManager().resolvedColorMode();
            });
        }

        m_colorModeConnection = this->appContext().colorMode().connectEvent(
            [this](Dom::ChangeEvent&) {
                refreshColorMode();
            });
        m_systemColorModeConnection = Platform::events().connect<SystemColorModeEvent>(
            [this](SystemColorModeEvent&) {
                if (this->appContext().colorMode().get() == ColorModeSetting::Auto)
                {
                    refreshColorMode();
                }
            });
        // The application menu restores the saved theme when it closes.
        m_appMenuConnection = appMenuAction().onClick([this](ActionClickEvent& event) {
            if (&event.form == &this->form() && this->visible() && previewInApp())
            {
                invalidatePreview();
            }
        });

        showPreview({});
    }

    template<IsDocumentsPage PageBase>
    void WithPreview<PageBase>::restoreViewState()
    {
        PageBase::restoreViewState();
        const bool previewVisible = (this->tabConfig() / L"Preview").template get<bool>();
        m_previewPanel.setVisible(previewVisible);
        refreshSizesNote();
    }

    // **Every point at which what the preview shows has moved.** The theme is taken once here, so
    // the panel and the application answer the same question at the same moment; asking the list
    // again while painting put the panel a preview delay ahead of the window.
    template<IsDocumentsPage PageBase>
    void WithPreview<PageBase>::invalidatePreview()
    {
        const AppTheme* theme = selectedTheme();
        m_previewPanel.setTheme(theme, themesManager().resolvedColorMode());

        // The tab carries the same theme in its icon.
        this->tab().invalidate();

        if (previewInApp())
        {
            if (theme)
            {
                themesManager().applyTheme(*theme);
            }
            this->form().invalidate();
        }
        else if (m_previewPanel.visible())
        {
            m_previewPanel.invalidate();
        }
    }

    template<IsDocumentsPage PageBase>
    void WithPreview<PageBase>::showPreview(const NodePreview& preview)
    {
        m_showSizesNote = preview.showSizesNote;
        m_previewPanel.showPage(preview);
        refreshSizesNote();
    }

    template<IsDocumentsPage PageBase>
    void WithPreview<PageBase>::visibilityChanged()
    {
        if (!this->visible())
        {
            return;
        }

        m_previewInAppButton.invalidateState(AnimationMode::Off);
        if (!previewInApp())
        {
            themesManager().restoreSelectedTheme();
        }
        refreshSizesNote();
        refreshColorMode(AnimationMode::Off);
    }

    template<IsDocumentsPage PageBase>
    bool WithPreview<PageBase>::previewInApp() const
    {
        return (this->settings().appConfig() / k_previewInAppAttrName).template get<bool>();
    }

    template<IsDocumentsPage PageBase>
    void WithPreview<PageBase>::refreshColorMode(const AnimationMode animation)
    {
        if (!this->visible())
        {
            return;
        }

        m_darkModeButton.invalidateState(animation);
        m_lightModeButton.invalidateState(animation);
        invalidatePreview();
    }

    template<IsDocumentsPage PageBase>
    void WithPreview<PageBase>::refreshSizesNote()
    {
        m_previewPanel.setSizesNoteVisible(m_showSizesNote && !previewInApp());
    }
}
