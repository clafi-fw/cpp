module ClaFi.Core.Transfer.Source;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Formats;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    FormatList Source::nativeFormats() const
    {
        FormatList result{};
        result.reserve(m_nativeEntries.size());
        for (const FormatEntryPtr& entry : m_nativeEntries)
        {
            result.push_back(entry->format);
        }

        return result;
    }

    FormatList Source::advertisedFormats() const
    {
        FormatList result = nativeFormats();
        const ConversionTable& table = ConversionTable::instance();
        for (const FormatEntryPtr& entry : m_nativeEntries)
        {
            for (const Format& reachable : table.directTargetFormats(entry->format))
            {
                if (!findFormat(result, reachable))
                    result.push_back(reachable);
            }
        }

        return result;
    }

    bool Source::provides(const Format& format) const
    {
        if (findPayload(m_nativeEntries, format))
            return true;

        const ConversionTable& table = ConversionTable::instance();
        for (const FormatEntryPtr& entry : m_nativeEntries)
        {
            if (table.has(entry->format, format))
                return true;
        }

        return false;
    }

    const Payload* Source::content(const Format& format)
    {
        if (const Payload* held = findPayload(m_nativeEntries, format))
            return held;

        if (const Payload* converted = findPayload(m_conversionCache, format))
            return converted;

        const ConversionTable& table = ConversionTable::instance();
        for (const FormatEntryPtr& entry : m_nativeEntries)
        {
            const Converter converter = table.find(entry->format, format);
            if (!converter)
                continue;

            m_conversionCache.push_back(std::make_unique<FormatEntry>(
                FormatEntry{ format, converter(entry->content) }));
            return &m_conversionCache.back()->content;
        }

        return nullptr;
    }

    const Payload* Source::findPayload(const FormatEntryList& entries, const Format& format) const
    {
        for (const FormatEntryPtr& entry : entries)
        {
            if (entry->format == format)
                return &entry->content;
        }

        return nullptr;
    }
}
