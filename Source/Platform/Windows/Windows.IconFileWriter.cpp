module;
#include "Windows.Headers.h"

module ClaFi.Platform.Windows.IconFileWriter;

import ClaFi.Core.Graphics.Png;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    IconFileWriter::IconFileWriter(const std::wstring_view filePath)
        :
        m_fileStream{ std::filesystem::path{ filePath }, std::ios::binary | std::ios::trunc }
    {
        if (!m_fileStream.is_open())
        {
            throw std::runtime_error{ "Could not open file for writing." };
        }
        writeZerosIntoBinaryStream(m_fileStream, sizeof(IconDirectory) + k_maxIcons * sizeof(IconEntry));
    }

    IconFileWriter::~IconFileWriter()
    {
        finalizeAndClose();
    }

    void IconFileWriter::addBitmap(const std::uint32_t width, const std::uint32_t height,
        const Color* pixelData, const std::intptr_t stride)
    {
        if (!m_fileStream.is_open() || !pixelData || !width || !height)
        {
            return;
        }
        if (m_entries.size() == k_maxIcons)
        {
            throw std::length_error{ "The icon directory is full." };
        }

        const std::intptr_t rowStep = stride ? stride : static_cast<std::intptr_t>(width);
        IconEntry entry{};
        entry.offset = static_cast<std::uint32_t>(m_fileStream.tellp());
        entry.width = width >= 256 ? 0 : static_cast<std::uint8_t>(width);
        entry.height = height >= 256 ? 0 : static_cast<std::uint8_t>(height);
        if (width >= 256 || height >= 256)
        {
            Graphics::Bitmap bitmap{ IntSize{ static_cast<int>(width), static_cast<int>(height) } };
            for (int y = 0; y < bitmap.height(); ++y)
            {
                const Color* row = pixelData + (bitmap.height() - 1 - y) * rowStep;
                std::copy_n(row, width, bitmap.pixel(0, y));
            }
            const std::optional<std::string> bytes = Graphics::encodePng(bitmap);
            if (!bytes)
            {
                return;
            }
            m_fileStream.write(bytes->data(), static_cast<std::streamsize>(bytes->size()));
        }
        else
        {
            BITMAPINFOHEADER header{};
            header.biSize = sizeof(header);
            header.biWidth = static_cast<LONG>(width);
            header.biHeight = static_cast<LONG>(height * 2); // includes the mask below the pixels
            header.biPlanes = 1;
            header.biBitCount = 32;
            header.biCompression = BI_RGB;
            m_fileStream.write(reinterpret_cast<const char*>(&header), sizeof(header));
            for (std::uint32_t y = 0; y < height; ++y)
            {
                const Color* row = pixelData + y * rowStep;
                m_fileStream.write(reinterpret_cast<const char*>(row), width * sizeof(Color));
            }
            const std::size_t maskStride = ((width + 31u) / 32u) * 4u;
            writeZerosIntoBinaryStream(m_fileStream, maskStride * height);
        }
        entry.size = static_cast<std::uint32_t>(m_fileStream.tellp()) - entry.offset;
        m_entries.push_back(entry);
    }

    void IconFileWriter::finalizeAndClose()
    {
        if (!m_fileStream.is_open())
        {
            return;
        }

        m_fileStream.seekp(0, std::ios::beg);
        IconDirectory directory{};
        directory.count = static_cast<std::uint16_t>(m_entries.size());
        m_fileStream.write(reinterpret_cast<const char*>(&directory), sizeof(directory));
        for (const IconEntry& entry : m_entries)
        {
            m_fileStream.write(reinterpret_cast<const char*>(&entry), sizeof(entry));
        }
        m_fileStream.close();
    }
}
