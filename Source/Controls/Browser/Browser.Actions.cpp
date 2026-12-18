module ClaFi.Browser.Actions;

import ClaFi.Icons.BrowseBackIcon;
import ClaFi.Icons.BrowseForwardIcon;
import ClaFi.Icons.PlusMark;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Browser::Actions
{
    // **These are constructed before main**, so nothing built here may touch the platform, the
    // theme or the text engine - none of them exists yet. Text is a string and its runs, and
    // EventComponent connects handlers into a map of its own, so both are safe; anything added
    // to an action below has to answer the same question. The same rule ClaFi::StdActions
    // states for the standard set.
    Action Open{
        Text{ L"Open" }
        // ,Shortcut{ vkReturn } - it won't let you press any other button
    };
    Action OpenInNewTab{
        Text{ L"Open in new tab" }
    };
    Action back{
        Text{ L"Back" },
        Shortcut{ Keys::Left, { .alt = true } },
        Action::OnDrawIcon{ Icons::BrowseBackIcon::draw }
    };
    Action forward{
        Text{ L"Forward" },
        Shortcut{ Keys::Right, { .alt = true } },
        Action::OnDrawIcon{ Icons::BrowseForwardIcon::draw }
    };
    Action newTab{
        Text{ L"New tab" },
        Shortcut{ L'T', { .ctrl = true } },
        Action::OnDrawIcon{ Icons::PlusMark::draw }
    };
    Action closeTab{
        Text{ L"Close tab" },
        Shortcut{ L'W', { .ctrl = true } },
        Shortcut{ Keys::F4, { .ctrl = true } }
    };

    void registerAll()
    {
        static AppActions::Group group;
        group.registerOnce({ Open, OpenInNewTab, back, forward, newTab, closeTab });
    }

}
