export module ClaFi.Platform.Windows.IconFileWriter;

import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
#pragma pack(push, 1)
    struct IconDirectory
    {
        std::uint16_t reserved{};
        std::uint16_t type{ 1 };
        std::uint16_t count{};
    };

    struct IconEntry
    {
        std::uint8_t width{};
        std::uint8_t height{};
        std::uint8_t colorCount{};
        std::uint8_t reserved{};
        std::uint16_t planes{ 1 };
        std::uint16_t bitCount{ 32 };
        std::uint32_t size{};
        std::uint32_t offset{};
    };
#pragma pack(pop)

    export class IconFileWriter
    {
    public:
        IconFileWriter(std::wstring_view filePath);
        ~IconFileWriter();
    public:
        // The first row is the bottom row. Stride counts pixels, with zero for packed rows.
        void addBitmap(std::uint32_t width, std::uint32_t height, const Color* pixelData,
            std::intptr_t stride);
        void finalizeAndClose();
    private:
        static constexpr std::size_t k_maxIcons{ 20 };
        std::ofstream m_fileStream;
        std::vector<IconEntry> m_entries{};
    };
}
