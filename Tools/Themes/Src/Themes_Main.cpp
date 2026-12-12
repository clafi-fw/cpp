module Themes_App.Main;

import ClaFiApps.StarterTheme;

import Themes_App.ThemeToCppCode;
import Themes_App.Consts;
import Themes_App.ThemesBrowser;

import ClaFi.Documents.Folder;
import ClaFi.Application.ThemesManager;
import ClaFi.App.ApplicationProperties;
import ClaFi.App.WindowApplication;
import ClaFi.App.ThemeIcon;

import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ClaFi;

    ApplicationProperties themesParams()
    {
        return {
            .name = Text{ L"Themes" },
            .publisher = L"ClaFi Framework",
            .description = Text{ L"Edits the themes other ClaFi applications use." },
            .version = CLAFI_APP_VERSION,
            .updates = UpdateSource{
                .repository = L"clafi-fw/cpp",
                .tagPrefix = L"Themes-v"
            },
            .elements = {
                {
                    .owner = L"Themes",
                    .provided = { k_testee, k_bestee },
                    .local = { k_stylePreview }
                }
            },
            .defaultTheme = { L"Default", ClaFiApps::starterTheme() },
            .linkScheme = k_themesLinkScheme,
            .linkHandler = [](const Url& url, IForm* source, InputStamp) {
                if (!source || url.authority() || !url.query().empty())
                {
                    return false;
                }
                FormBase& root = static_cast<FormBase&>(*source).rootForm();
                return &root == root.appContext().rootLoopForm()
                    && static_cast<Form<ThemesBrowser>&>(root).content()
                        .openElement(url.path(), url.fragment());
            },
            .usePublisherThemes = true
        };
    }

    void setNewThemeTemplate(ThemesManager& themes)
    {
        const NamedTheme& starter = themes.defaultTheme();
        themes.templates().push_back({
            .name = starter.name,
            .newStem = {},
            .document = std::make_unique<Dom::Value<AppTheme>>(nullptr, starter.theme)
        });
    }

    Dom::Dt::Section rootConfigBlueprint()
    {
        return {
            Dom::Dt::Value{ k_previewInAppAttrName, false },
            Dom::Dt::Value{ k_previewColorModeAttrName, ColorMode::Dark },
            Dom::Dt::Value{ k_codeContentAttrName, CodeContent::Full }
        };
    }

    Dom::Dt::Section tabEntryBlueprint()
    {
        return {
            Dom::Dt::Value{ k_tabIconAttrName, ThemeIconColors{} }
        };
    }

    Dom::Dt::Section tabConfigBlueprint()
    {
        return {
            Dom::Dt::Value{ L"Preview", true },
            Dom::Dt::Value{ k_viewAttrName, ThemeView::Design },
            Dom::Dt::Value{ k_themeDataAttrName, AppTheme{} }
        };
    }
}
