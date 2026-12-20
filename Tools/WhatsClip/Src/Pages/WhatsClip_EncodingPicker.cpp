module ClaFi.Tools.WhatsClip.EncodingPicker;

import ClaFi.Tools.WhatsClip.AutoPicker;
import ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    std::optional<EncodingEntry> EncodingPicker::manualEncoding() const
    {
        return manualEntry(m_encodings);
    }

    std::optional<EncodingEntry> EncodingPicker::detect(const std::wstring_view formatName,
        const std::string_view bytes) const
    {
        return detectEncoding(m_encodings, formatName, bytes);
    }

    DecodedText EncodingPicker::decode(const std::wstring_view formatName,
        const std::string_view bytes)
    {
        std::optional<EncodingEntry> entry = manualEncoding();
        if (!entry)
        {
            entry = detect(formatName, bytes);
            setDetectedName(entry ? entry->name : std::wstring_view{});
        }

        return entry ? entry->decode(bytes) : Decode::utf8(bytes);
    }
}
