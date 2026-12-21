export module Themes_App.HomePage;

import Themes_App.WithPreview;

import ClaFi.App.ThemesList;

import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;

// The page's box: the home page template is instantiated here, and clang wants what a template
// body names imported where it is instantiated.
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export class HomePage : public WithPreview<Documents::DocumentsHomePage<ThemesList>>
    {
    public:
        template<typename... Args>
        explicit HomePage(const CreateParams&, Args&&...);
    protected:
        const AppTheme* themeForPreview() override;
        void documentsRebuilt() override;
    private:
        using Base = WithPreview;
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    HomePage::HomePage(const CreateParams& params, Args&&... args)
        :
        Base{ params, std::forward<Args>(args)... }
    {
        // Wait for the current tile to settle before applying its theme.
        list().onItemPreview(this, &HomePage::refreshThemePreview);
        // A show enters the page at the list, and the list starts on its first tile.
        setCurrentItem(list());
        const Documents::DocumentTiles tiles = list().tiles();
        if (!tiles.empty())
        {
            tiles.front()->makeCurrentItem();
        }
    }
}
