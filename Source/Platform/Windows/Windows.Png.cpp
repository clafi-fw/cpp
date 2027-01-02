module;
#include "Windows.Headers.h"
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")

// **An implementation unit of the module that declared** decodePng, not of the Windows layer - see
// Windows.Transfer.cpp, which stands in the same relation to Clipboard.
module ClaFi.Core.Graphics.Png;

import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Graphics
{
    namespace
    {
        using Microsoft::WRL::ComPtr;
    }

    // **Through the PNG decoder alone**, not whichever codec claims the bytes: what was handed over
    // as a PNG is read as one or not at all. The frame is converted to straight BGRA, which is
    // what Bitmap holds, whatever depth, palette or interlace the file has.
    std::optional<Bitmap> decodePng(const std::string_view bytes)
    {
        if (bytes.empty() || bytes.size() > std::numeric_limits<DWORD>::max())
            return std::nullopt;

        ComPtr<IWICImagingFactory> factory;
        if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory))))
        {
            return std::nullopt;
        }

        // Over the caller's bytes, not a copy of them: they outlive the decode, which is the
        // rest of this function.
        ComPtr<IWICStream> stream;
        if (FAILED(factory->CreateStream(&stream)))
            return std::nullopt;
        BYTE* start = reinterpret_cast<BYTE*>(const_cast<char*>(bytes.data()));
        if (FAILED(stream->InitializeFromMemory(start, static_cast<DWORD>(bytes.size()))))
            return std::nullopt;

        ComPtr<IWICBitmapDecoder> decoder;
        if (FAILED(factory->CreateDecoder(GUID_ContainerFormatPng, nullptr, &decoder)))
            return std::nullopt;
        if (FAILED(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand)))
            return std::nullopt;

        ComPtr<IWICBitmapFrameDecode> frame;
        if (FAILED(decoder->GetFrame(0, &frame)))
            return std::nullopt;

        UINT width = 0;
        UINT height = 0;
        if (FAILED(frame->GetSize(&width, &height)) || !validBitmapSize(width, height))
            return std::nullopt;

        ComPtr<IWICFormatConverter> converter;
        if (FAILED(factory->CreateFormatConverter(&converter)))
            return std::nullopt;
        if (FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
        {
            return std::nullopt;
        }

        Bitmap result{ IntSize{ static_cast<int>(width), static_cast<int>(height) } };
        const UINT stride = static_cast<UINT>(width * sizeof(Color));
        const UINT size = stride * height;
        if (FAILED(converter->CopyPixels(nullptr, stride, size,
            reinterpret_cast<BYTE*>(result.data()))))
        {
            return std::nullopt;
        }

        return result;
    }

    namespace
    {
        bool canWriteUnfilteredBgr(const Bitmap& bitmap)
        {
            // A long pause to compress a screenshot can stall the next GPU submission.
            // Keep the PNG filter for gradients and photos. Flat runs compress well without it.
            constexpr int k_largeImagePixels = 6 * 1024 * 1024;
            const int width = bitmap.width();
            const int height = bitmap.height();
            if (width * height < k_largeImagePixels)
                return false;

            int repeats = 0;
            for (int y = 0; y < height; ++y)
            {
                const Color* row = bitmap.pixel(0, y);
                if (!row[0].isFullyOpaque())
                    return false;
                for (int x = 1; x < width; ++x)
                {
                    if (!row[x].isFullyOpaque())
                        return false;
                    repeats += row[x] == row[x - 1];
                }
            }
            return repeats * 2 >= width * height;
        }

        bool writeOpaqueRows(IWICBitmapFrameEncode& frame, const Bitmap& bitmap)
        {
            // Pack whole rows in a bounded buffer so a screenshot needs no second full bitmap.
            constexpr UINT k_bufferBytes = 256 * 1024;
            constexpr UINT k_colorBytes = 3;
            const UINT stride = static_cast<UINT>(bitmap.width()) * k_colorBytes;
            const UINT capacity = std::max(1u, k_bufferBytes / stride);
            const auto buffer = std::make_unique_for_overwrite<BYTE[]>(capacity * stride);
            const UINT height = static_cast<UINT>(bitmap.height());
            const Color* pixel = bitmap.data();
            for (UINT top = 0; top < height; top += capacity)
            {
                const UINT rows = std::min(capacity, height - top);
                const UINT size = rows * stride;
                for (UINT offset = 0; offset < size; offset += k_colorBytes)
                {
                    buffer[offset] = pixel->blue;
                    buffer[offset + 1] = pixel->green;
                    buffer[offset + 2] = pixel->red;
                    ++pixel;
                }
                if (FAILED(frame.WritePixels(rows, stride, size, buffer.get())))
                    return false;
            }
            return true;
        }
    }

    std::optional<std::string> encodePng(const Bitmap& bitmap)
    {
        const int width = bitmap.width();
        const int height = bitmap.height();
        if (!validBitmapSize(width, height))
            return std::nullopt;

        ComPtr<IWICImagingFactory> factory;
        if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory))))
        {
            return std::nullopt;
        }

        ComPtr<IStream> stream;
        if (FAILED(::CreateStreamOnHGlobal(nullptr, TRUE, &stream)))
            return std::nullopt;

        ComPtr<IWICBitmapEncoder> encoder;
        if (FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)))
            return std::nullopt;
        if (FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)))
            return std::nullopt;

        const bool useBgr = canWriteUnfilteredBgr(bitmap);
        ComPtr<IWICBitmapFrameEncode> frame;
        ComPtr<IPropertyBag2> options;
        if (FAILED(encoder->CreateNewFrame(&frame, useBgr ? options.GetAddressOf() : nullptr)))
            return std::nullopt;
        if (options)
        {
            wchar_t name[] = L"FilterOption";
            PROPBAG2 filter{};
            filter.pstrName = name;
            VARIANT value{};
            value.vt = VT_UI1;
            value.bVal = WICPngFilterNone;
            if (FAILED(options->Write(1, &filter, &value)))
            {
                options.Reset();
            }
        }
        if (FAILED(frame->Initialize(options.Get())))
            return std::nullopt;
        if (FAILED(frame->SetSize(static_cast<UINT>(width), static_cast<UINT>(height))))
            return std::nullopt;

        WICPixelFormatGUID format = useBgr ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
        if (FAILED(frame->SetPixelFormat(&format)))
            return std::nullopt;
        if (useBgr && format == GUID_WICPixelFormat24bppBGR)
        {
            if (!writeOpaqueRows(*frame.Get(), bitmap))
                return std::nullopt;
        }
        else
        {
            const UINT stride = static_cast<UINT>(width * sizeof(Color));
            const UINT size = stride * static_cast<UINT>(height);
            Color* pixels = const_cast<Color*>(bitmap.data());
            if (format != GUID_WICPixelFormat32bppBGRA || FAILED(frame->WritePixels(
                static_cast<UINT>(height), stride, size, reinterpret_cast<BYTE*>(pixels))))
            {
                return std::nullopt;
            }
        }
        if (FAILED(frame->Commit()) || FAILED(encoder->Commit()))
            return std::nullopt;

        STATSTG stats{};
        if (FAILED(stream->Stat(&stats, STATFLAG_NONAME)))
            return std::nullopt;
        std::string bytes(static_cast<std::size_t>(stats.cbSize.QuadPart), '\0');
        LARGE_INTEGER start{};
        if (FAILED(stream->Seek(start, STREAM_SEEK_SET, nullptr)))
            return std::nullopt;
        ULONG read = 0;
        if (FAILED(stream->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &read)))
            return std::nullopt;
        if (read != bytes.size())
            return std::nullopt;

        return bytes;
    }
}
