module ClaFi.Core.Transfer.Clipboard;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Source;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Graphics.Png;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Transfer.Bytes;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    std::uint64_t Clipboard::generation()
    {
        // **Asked through** offer(), because that is where a platform notices. Windows reads its
        // sequence counter there and Wayland compares the selection handle, so until one of them
        // has been asked nothing here has been told the clipboard moved.
        [[maybe_unused]] const Offer* current = offer();
        return m_generation;
    }

    std::optional<FormatMatch> Clipboard::findFormatMatch(const FormatList& accepted)
    {
        Offer* current = offer();
        if (!current)
            return std::nullopt;

        return current->findFormatMatch(accepted);
    }

    EventDispatcher& Clipboard::events()
    {
        if (!m_watching)
        {
            // Raised before the call rather than after it. A platform that notices a selection
            // while it is starting up reports it through clipboardChanged, and an application
            // connecting from that handler would come back through here and start twice.
            m_watching = true;
            startWatching();
        }

        return m_events;
    }

    // Clipboard::SourceOffer

    Clipboard::SourceOffer::SourceOffer(Clipboard& owner)
        :
        m_owner{ owner }
    {
    }

    FormatList Clipboard::SourceOffer::advertisedFormats() const
    {
        const Source* source = m_owner.m_source.get();
        if (!source)
            return {};

        FormatList result{};
        for (const Format& format : source->advertisedFormats())
        {
            const Format listed = format.kind() == Format::Kind::Standard
                ? cachedPlatformFormat(format.standard())
                : format;
            if (!findFormat(result, listed))
                result.push_back(listed);
        }

        return result;
    }

    const Format* Clipboard::SourceOffer::platformFormat(const StandardFormat standard) const
    {
        const Source* source = m_owner.m_source.get();
        static const Format png = Png::format();
        if (standard == StandardFormat::Picture && source && source->provides(png))
        {
            return &png;
        }
        if (!source || !source->provides(Format::Of(standard)))
            return nullptr;

        return &cachedPlatformFormat(standard);
    }

    Payload Clipboard::SourceOffer::read(const Format& format)
    {
        Source* source = m_owner.m_source.get();
        if (!source)
            return {};

        if (format.kind() == Format::Kind::Standard)
        {
            if (format.standard() == StandardFormat::Picture)
            {
                if (const Payload* png = source->content(Png::format()))
                {
                    const std::string& bytes = std::any_cast<const std::string&>(*png);
                    std::optional<Graphics::Bitmap> picture = Graphics::decodePng(bytes);
                    return picture ? Payload{ std::move(*picture) } : Payload{};
                }
            }
            const Payload* content = source->content(format);
            return content ? *content : Payload{};
        }

        // A platform name is answered as the bytes it would carry, the way the other offers
        // answer a name nothing here decodes.
        if (standardFormatFor(format))
            return Payload{ readBytes(format) };

        const Payload* content = source->content(format);
        return content ? *content : Payload{};
    }

    // **What this package would send.** Nothing is sent while this process holds the selection,
    // so the bytes are written here rather than read - the platform's spelling for a
    // framework format, under its own name or the platform's, the format's own for the rest.
    // A reader is handed what another application would receive, whoever owns the clipboard.
    std::string Clipboard::SourceOffer::readBytes(const Format& format)
    {
        Source* source = m_owner.m_source.get();
        if (!source)
            return {};

        if (format == Picture::format() && source->provides(Png::format()))
        {
            return readBytes(Png::format());
        }
        const std::optional<StandardFormat> standard = standardFormatFor(format);
        const Format held = standard ? Format::Of(*standard) : format;
        return m_owner.encodeSourceBytes(held).value_or(std::string{});
    }

    std::optional<StandardFormat> Clipboard::SourceOffer::standardFormatFor(const Format& format)
    {
        if (format.kind() != Format::Kind::Custom)
            return std::nullopt;

        for (const StandardFormat standard : k_standardFormats)
        {
            if (platformFormatOf(standard) == format)
                return standard;
        }

        return std::nullopt;
    }

    const Format& Clipboard::SourceOffer::cachedPlatformFormat(const StandardFormat standard) const
    {
        const auto found = m_platformFormats.find(standard);
        if (found != m_platformFormats.end())
            return found->second;

        return m_platformFormats.emplace(standard, platformFormatOf(standard)).first->second;
    }

    void Clipboard::holdSource(Source&& source)
    {
        m_source = std::make_unique<Source>(std::move(source));
        ++m_generation;
    }

    Source* Clipboard::heldSource()
    {
        return m_source.get();
    }

    std::optional<std::string> Clipboard::encodeSourceBytes(const Format& format)
    {
        const Payload* content = m_source ? m_source->content(format) : nullptr;
        if (!content)
        {
            return std::nullopt;
        }
        if (format.kind() == Format::Kind::Standard)
        {
            switch (format.standard())
            {
                case StandardFormat::Text:
                {
                    const auto* text = std::any_cast<std::wstring>(content);
                    return text ? nativeTextBytes(*text) : std::string{};
                }
                case StandardFormat::Files:
                    return nativeFileBytes(std::any_cast<const FileSelection&>(*content));
                case StandardFormat::Picture:
                    // A PNG travels under its own format.
                    return std::string{};
            }
        }
        return toBytes(format, *content);
    }

    void Clipboard::dropSource()
    {
        if (!m_source)
            return;

        m_source.reset();
        ++m_generation;
    }

    void Clipboard::holdOffer(std::unique_ptr<Offer> offer)
    {
        m_offer = std::move(offer);
        ++m_generation;
    }

    Offer* Clipboard::heldOffer()
    {
        return m_offer.get();
    }

    void Clipboard::dropOffer()
    {
        if (!m_offer)
            return;

        m_offer.reset();
        ++m_generation;
    }

    Offer* Clipboard::localSourceOffer()
    {
        return m_source ? &m_sourceOffer : nullptr;
    }

    void Clipboard::clipboardChanged()
    {
        m_events.emit<ClipboardChangeEvent>();
    }

    void Clipboard::setText(std::wstring text, const InputStamp stamp)
    {
        Source source{};
        source.add<PlainText>(std::move(text));
        set(std::move(source), stamp);
    }
}
