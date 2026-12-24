module;
#include "../Y-Core/System/Switches.h"
#include "ClaFi.WindowBricks.h"

module ClaFi.App.WindowApplication;

#if CLAFI_APP_MENU
import ClaFi.App.AppMenu;
#else
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.System.Utils;
#endif
import ClaFi.App.ApplicationProperties;
import ClaFi.Core.DomEngine_Dt;

namespace ClaFi
{
    Dom::Dt::Section WindowApplicationBase::appMenuConfig()
    {
#if CLAFI_APP_MENU
        return createAppMenuConfigSchema();
#else
        return {};
#endif
    }

    void WindowApplicationBase::connectWindowBricks(const ApplicationProperties& properties)
    {
#if CLAFI_APP_MENU
        m_appMenuConnection = connectAppMenu(
            m_context, m_themesManager, properties.linkScheme, properties.linkHandler);
#else
        if (!properties.linkScheme.empty() && properties.linkHandler
            && !m_context.registerLinkHandler(properties.linkScheme, properties.linkHandler))
        {
            noReach("Application link scheme is invalid or already registered");
        }
#endif
    }
}
