export module PascalScripts_App.ScriptsBrowser;

import PascalScripts_App.AppIcon;
import PascalScripts_App.ScriptFolderPage;
import PascalScripts_App.ScriptPage;
import PascalScripts_App.Scripts;
import PascalScripts_App.Language;

import ClaFi.Browser.Control;
import ClaFi.Documents.Browser;
import ClaFi.Documents.HomePage;
// The home page's list and box: the page is instantiated here, and clang wants what a template
// body names imported where it is instantiated.
import ClaFi.Documents.List;

import ClaFi.Controls.AppButton;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.StdActions;

import ClaFi.Core.Foundation;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // The browser over the scripts folder: the home page as the framework lists a folder, and a
    // script page over each file.
    export class ScriptsBrowser
        : public Documents::DocumentsBrowser<ScriptFolderPage, ScriptPage>
    {
    public:
        template<typename... Args>
        explicit ScriptsBrowser(const CreateParams&, Args&&...);
    private:
        using Base = Documents::DocumentsBrowser<ScriptFolderPage, ScriptPage>;
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    ScriptsBrowser::ScriptsBrowser(const CreateParams& params, Args&&... args)
        :
        Base{ params, std::forward<Args>(args)... }
    {
        // The mark itself is in AppIcon, so the same drawing answers the button and the icon
        // file. The button states its own view mode and icon size; nothing here restates them.
        appButton().onDrawIcon(AppIcon::drawIcon);
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &StdActions::find && currentPage()
                && currentPage()->tag().value == Documents::k_homePageTag)
            {
                event.claim({});
            }
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &StdActions::find && currentPage()
                && currentPage()->tag().value == Documents::k_homePageTag)
            {
                static_cast<ScriptFolderPage&>(*currentPage()).startSearch();
            }
        });
        const ScriptsFolder& scripts = static_cast<const ScriptsFolder&>(folder());
        const std::wstring_view caption = scripts.language().windowTitle();
        if (!caption.empty())
        {
            form().setWindowTitle(caption);
        }
    }
}
