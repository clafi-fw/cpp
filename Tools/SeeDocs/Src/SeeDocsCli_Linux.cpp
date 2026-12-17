import SeeDocs_App.Cli;

import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

// **The whole of what this entry point knows about Linux**: the arguments arrive as UTF-8 and are
// widened once, here. The commands are in SeeDocs_App.Cli, beside the Win32 entry point that
// names them the same way.
//
//   cmake -S . -B build -G Ninja -DCLAFI_PLATFORM=wayland \
//         -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-stdlib=libc++
//   cmake --build build --target SeeDocsCli
//   ./build/SeeDocsCli check "$project_folder"

int main(int argc, char** argv)
{
    SeeDocs_App::Arguments arguments;
    for (int i = 1; i < argc; ++i)
        arguments.push_back(ClaFi::fromUtf8(argv[i]));

    return SeeDocs_App::run(std::move(arguments));
}
