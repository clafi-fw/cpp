module ClaFi.Core.Transfer.Offer;

import ClaFi.Core.Transfer.Bytes;
import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Formats;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    Payload Offer::readCustomPayload(const Format& format)
    {
        const std::string bytes = readBytes(format);
        return bytes.empty() ? Payload{} : fromBytes(format, bytes);
    }

    std::optional<FormatMatch> Offer::findFormatMatch(const FormatList& accepted) const
    {
        const FormatList advertised = advertisedFormats();
        const ConversionTable& table = ConversionTable::instance();
        for (const Format& wanted : accepted)
        {
            const bool served = wanted.kind() == Format::Kind::Standard
                ? platformFormat(wanted.standard()) != nullptr
                : findFormat(advertised, wanted) != nullptr;
            if (served)
                return FormatMatch{ wanted, wanted };

            for (const Format& offered : advertised)
            {
                if (table.has(offered, wanted))
                    return FormatMatch{ offered, wanted };
            }
        }

        return std::nullopt;
    }

    Payload Offer::readMatchedPayload(const FormatMatch& match)
    {
        Payload payload = read(match.sourceFormat);
        if (!payload.has_value())
            return {};

        if (match.sourceFormat == match.targetFormat)
            return payload;

        const Converter converter = ConversionTable::instance().find(
            match.sourceFormat, match.targetFormat);
        if (!converter)
            return {};

        return converter(payload);
    }
}
