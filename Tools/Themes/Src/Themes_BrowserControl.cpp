module Themes_App.ThemesBrowser;

import Themes_App.Consts;
import Themes_App.ThemePage;

import ClaFi.Application.ThemesManager;
import ClaFi.App.ThemeIcon;

import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.Page;

import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Browser.Settings;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Browser;

    ThemesBrowser::~ThemesBrowser()
    {
        // Written while the pages still stand; the base takes them down after this.
        for (BrowserTab& tab : tabs())
            if (tab.browserPage())
                ThemesBrowser::saveViewState(tab);
    }

    bool ThemesBrowser::openElementStyle(const std::wstring_view themePath,
        const std::wstring_view styleName)
    {
        if (!themePath.starts_with(L'/') || styleName.empty())
        {
            return false;
        }

        const BrowserPage* selectedPage = currentPage();
        if (!selectedPage)
        {
            return false;
        }
        if (const auto* theme = static_cast<const ThemePage*>(documentPageOf(selectedPage));
            theme && theme->pageData().path() == themePath)
        {
            if (!theme->tabTheme().styles.find(styleName))
            {
                return false;
            }
            goTo(Url{ themePath, styleAnchor(styleName) });
            return true;
        }

        const PageData* themePageData = findOrCreatePageData(themePath);
        if (!themePageData || !isDocumentPage(*themePageData))
        {
            return false;
        }
        const std::filesystem::path themeFile = documentFileOf(*themePageData);
        if (themeFile.empty())
        {
            return false;
        }
        const UserTheme theme = { themeFile, storageFolder(*themePageData) };
        if (!theme.readable() || !theme.theme().styles.find(styleName))
        {
            return false;
        }

        goToLater(Url{ themePath, styleAnchor(styleName) });
        return true;
    }

    void ThemesBrowser::drawTabIcon(BrowserTab& tab, DrawIconEvent& event)
    {
        const PageData* pageData = tab.pageData();
        if (!pageData || !isDocumentPage(*pageData))
        {
            Base::drawTabIcon(tab, event);
            return;
        }
        drawThemeIcon(event, tabIconColors(tab));
    }

    // Writes into the entry what the icon is drawn from, for the runs in which this tab is
    // restored and never opened.
    void ThemesBrowser::saveViewState(BrowserTab& tab)
    {
        if (const ThemeIconColors* icon = loadedTabIconColors(tab))
        {
            (settings().tabEntry(tab.id()) / k_tabIconAttrName).set(*icon);
        }
    }

    const ThemeIconColors* ThemesBrowser::loadedTabIconColors(const BrowserTab& tab)
    {
        const auto* theme = static_cast<const ThemePage*>(documentPageOf(tab.browserPage()));
        return theme ? &theme->tabIcon() : nullptr;
    }

    ThemeIconColors ThemesBrowser::tabIconColors(const BrowserTab& tab)
    {
        if (const ThemeIconColors* icon = loadedTabIconColors(tab))
        {
            return *icon;
        }
        return (settings().tabEntry(tab.id()) / k_tabIconAttrName).get<ThemeIconColors>();
    }
}
