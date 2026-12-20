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

    bool ThemesBrowser::openElement(const std::wstring_view themePath, const std::wstring_view name)
    {
        if (!themePath.starts_with(L'/') || name.empty())
        {
            return false;
        }

        const BrowserPage* page = currentPage();
        if (!page)
        {
            return false;
        }
        if (const auto* theme = static_cast<const ThemePage*>(documentPageOf(page));
            theme && theme->pageData().path() == themePath)
        {
            if (!theme->tabTheme().styles.find(name))
            {
                return false;
            }
            goTo(Url{ themePath, styleAnchor(name) });
            return true;
        }

        const PageData* data = findPageData(themePath);
        if (!data || !isDocumentPage(*data))
        {
            return false;
        }
        const std::filesystem::path file = documentFileOf(*data);
        if (file.empty())
        {
            return false;
        }
        const UserTheme theme = { file, storageFolder(*data) };
        if (!theme.readable() || !theme.theme().styles.find(name))
        {
            return false;
        }

        goToLater(Url{ themePath, styleAnchor(name) });
        return true;
    }

    void ThemesBrowser::drawTabIcon(BrowserTab& tab, DrawIconEvent& event)
    {
        const PageData* data = tab.pageData();
        if (!data || !isDocumentPage(*data))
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
        if (const ThemeIconColors* icon = openTabIcon(tab))
        {
            (settings().tabEntry(tab.id()) / k_tabIconAttrName).set(*icon);
        }
    }

    const ThemeIconColors* ThemesBrowser::openTabIcon(const BrowserTab& tab)
    {
        const auto* theme = static_cast<const ThemePage*>(documentPageOf(tab.browserPage()));
        return theme ? &theme->tabIcon() : nullptr;
    }

    ThemeIconColors ThemesBrowser::tabIconColors(const BrowserTab& tab)
    {
        if (const ThemeIconColors* icon = openTabIcon(tab))
        {
            return *icon;
        }
        return (settings().tabEntry(tab.id()) / k_tabIconAttrName).get<ThemeIconColors>();
    }
}
