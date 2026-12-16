export module ClaFi.Platform.Wayland.DataTransfer;

import ClaFi.Platform.Wayland.Display;

import ClaFi.Core.Transfer.Formats;
import ClaFi.StdLib;

export namespace ClaFi::PlatformImplementation::Wayland
{
    [[nodiscard]] std::string fileUris(const Transfer::FileSelection&, bool gnome);
    [[nodiscard]] std::optional<Transfer::FileSelection> readFileUris(std::string_view, bool gnome, bool cut);
    [[nodiscard]] std::string readOffer(DisplayManager&, const SelectionOffer&, const char* mimeName, std::error_code&);
    void writeAll(int fd, std::string_view bytes);
}
