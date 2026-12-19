import SeeDocs_App.Cli;

import ClaFi.App.CommandLine;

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
    return SeeDocs_App::run(ClaFi::programArguments(argc, argv));
}
