// **The whole of what this entry point knows about Wayland**: the two types the application is
// built out of. The showcase itself is in MillScene_App.Main, beside the Win32 entry point that
// names it the same way. A missing compositor is thrown from the platform's constructor, naming
// what was looked for, and ends the process as an uncaught exception does.
//
//   cmake -S . -B build -G Ninja -DCLAFI_PLATFORM=wayland \
//         -DCMAKE_CXX_COMPILER=clang++-22 -DCMAKE_CXX_FLAGS=-stdlib=libc++
//   cmake --build build
//   ./build/MillScene

import MillScene_App.Main;

import ClaFi.Platform.Wayland;

import ClaFi.App.CommandLine;

import ClaFi.StdLib;

int main(int argumentCount, char** argumentList)
{
    using namespace ClaFi;

    // The arguments arrive as bytes; the showcase reads them as the text they stand for.
    MillScene_App::MillSceneApplication<WaylandPlatform> app{
        WaylandPlatform::Params{},
        programArguments(argumentCount, argumentList)
    };

    return app.run();
}
