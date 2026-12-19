export module Themes_App.ThemesBrowser;

import Themes_App.AppIcon;
import Themes_App.HomePage;
import Themes_App.ThemePage;

import ClaFi.App.ThemeIcon;
import ClaFi.Application.ThemesManager;

import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;

import ClaFi.Browser.Control;

import ClaFi.Controls.AppButton;
import ClaFi.Controls.Panel;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;
    using namespace ::ClaFi::Browser;

    export class ThemesBrowser : public Documents::DocumentsBrowser<HomePage, ThemePage>
    {
    public:
        template<typename... Args>
        explicit ThemesBrowser(const CreateParams& params, ThemesManager& themes, Args&&... args);
        ~ThemesBrowser() override;
    public:
        bool openElement(std::wstring_view themePath, std::wstring_view name);
    protected:
        Documents::DocumentPropertiesPanel& createDocumentPropertiesPanel(Panel& parent) override;
        void drawTabIcon(BrowserTab&, DrawIconEvent&) override;
        void saveViewState(BrowserTab&) override;
    private:
        using Base = Documents::DocumentsBrowser<HomePage, ThemePage>;
    private:
        [[nodiscard]] static const ThemeIconColors* openTabIcon(const BrowserTab&);
        // What an unopened tab's icon is drawn from, out of the tab's entry.
        [[nodiscard]] ThemeIconColors tabIconColors(const BrowserTab&);
    };

    template<typename... Args>
    ThemesBrowser::ThemesBrowser(const CreateParams& params, ThemesManager& themes, Args&&... args)
        :
        Base{ params, static_cast<Documents::DocumentsFolder*>(&themes),
            std::forward<Args>(args)... }
    {
        appButton().onDrawIcon(AppIcon::drawIcon);
        setCurrentItem(pageControl());
    }
}
