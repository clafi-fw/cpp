module ClaFi.Core.Transfer.Bytes;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Formats;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    std::string toBytes(const Format& format, const Payload& payload)
    {
        if (const ByteCodec* codec = ByteCodecTable::instance().find(format))
            return codec->toBytes(payload);

        // Nothing is registered, so the content is the bytes themselves.
        const std::string* bytes = std::any_cast<std::string>(&payload);
        return bytes ? *bytes : std::string{};
    }

    Payload fromBytes(const Format& format, const std::string_view bytes)
    {
        if (const ByteCodec* codec = ByteCodecTable::instance().find(format))
            return codec->fromBytes(bytes);

        return Payload{ std::string{ bytes } };
    }

    ByteCodecTable& ByteCodecTable::instance()
    {
        static ByteCodecTable table{};
        return table;
    }

    void ByteCodecTable::add(Format format, const ByteCodec codec)
    {
        m_entries.push_back(Entry{ std::move(format), codec });
    }

    const ByteCodec* ByteCodecTable::find(const Format& format) const
    {
        for (const Entry& entry : m_entries)
        {
            if (entry.format == format)
                return &entry.codec;
        }

        return nullptr;
    }

    FormatList ByteCodecTable::registeredFormats() const
    {
        FormatList result{};
        result.reserve(m_entries.size());
        for (const Entry& entry : m_entries)
        {
            result.push_back(entry.format);
        }

        return result;
    }
}
