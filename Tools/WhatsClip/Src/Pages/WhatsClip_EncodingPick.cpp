module ClaFi.Tools.WhatsClip.EncodingPick;

import ClaFi.Tools.WhatsClip.AutoPick;
import ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    std::optional<EncodingEntry> EncodingPick::pickedEncoding() const
    {
        return pickedEntry(m_encodings);
    }

    std::optional<EncodingEntry> EncodingPick::detect(const std::wstring_view formatName,
        const std::string_view bytes) const
    {
        return detectEncoding(m_encodings, formatName, bytes);
    }

    DecodedText EncodingPick::decode(const std::wstring_view formatName,
        const std::string_view bytes)
    {
        std::optional<EncodingEntry> entry = pickedEncoding();
        if (!entry)
        {
            entry = detect(formatName, bytes);
            setDetectedName(entry ? entry->name : std::wstring_view{});
        }

        return entry ? entry->decode(bytes) : Decode::utf8(bytes);
    }
}
