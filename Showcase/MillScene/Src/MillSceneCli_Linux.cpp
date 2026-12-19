import MillScene_App.Cli;
import MillScene_App.Options;

import ClaFi.Platform.Linux.ConsoleApplication;

import ClaFi.App.CommandLine;

import ClaFi.StdLib;

// **The whole of what this console entry point knows about Linux**: the arguments arrive as UTF-8
// and are widened once, here. The application itself is in MillScene_App.Cli.
int main(int argumentCount, char** argumentList)
{
    ClaFi::LinuxConsoleApplication app{
        MillScene_App::millSceneProperties(L"MillSceneCli"),
        MillScene_App::k_renderOptions,
        ClaFi::programArguments(argumentCount, argumentList)
    };
    return MillScene_App::runMillSceneCli(app);
}
