import MillScene_App.Cli;
import MillScene_App.Options;

import ClaFi.App.CommandLine;
import ClaFi.Platform.Windows;

import ClaFi.StdLib;

// **The whole of what this console entry point knows about Windows**: the arguments the console
// subsystem hands over as wide strings. The application itself is in MillScene_App.Cli.
int wmain(int argumentCount, wchar_t** argumentList)
{
    ClaFi::Win32ConsoleApplication app{
        MillScene_App::millSceneProperties(L"MillSceneCli"),
        MillScene_App::k_renderOptions,
        ClaFi::programArguments(argumentCount, argumentList)
    };
    return MillScene_App::runMillSceneCli(app);
}
