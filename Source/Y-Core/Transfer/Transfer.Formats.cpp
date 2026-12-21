module ClaFi.Core.Transfer.Formats;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    Format Format::Of(const StandardFormat standardFormat)
    {
        return Format{ standardFormat };
    }

    Format Format::Custom(std::wstring name)
    {
        return Format{ std::move(name) };
    }

    Format::Kind Format::kind() const
    {
        return static_cast<Kind>(m_identity.index());
    }

    StandardFormat Format::standard() const
    {
        const StandardFormat* held = std::get_if<StandardFormat>(&m_identity);
        if (!held)
            noReach("Transfer::Format::standard asked of a format that is not a standard one");

        return *held;
    }

    const std::wstring& Format::name() const
    {
        const std::wstring* held = std::get_if<std::wstring>(&m_identity);
        if (!held)
            noReach("Transfer::Format::name asked of a format that carries no name");

        return *held;
    }

    Format::Format(Identity identity)
        :
        m_identity{ std::move(identity) }
    {
    }

    const Format* findFormat(const FormatList& formats, const Format& wanted)
    {
        const auto found = std::ranges::find(formats, wanted);
        return found == formats.end() ? nullptr : &*found;
    }

    const Format* findFormat(const FormatList& formats, const std::wstring_view name)
    {
        for (const Format& format : formats)
        {
            if (format.kind() == Format::Kind::Custom && format.name() == name)
                return &format;
        }
        return nullptr;
    }

    namespace
    {
        template<typename Spelling, typename Name>
        [[nodiscard]] const Format* findPreferred(const FormatList& formats,
            std::span<const Spelling> spellings, Name name)
        {
            for (const Spelling spelling : spellings)
            {
                for (const Format& listed : formats)
                {
                    if (listed.kind() == Format::Kind::Custom
                        && equalIgnoringAsciiCase(name(listed.name()), spelling))
                    {
                        return &listed;
                    }
                }
            }

            return nullptr;
        }
    }

    const Format* preferredFormat(const FormatList& formats,
        const std::span<const std::wstring_view> spellings)
    {
        return findPreferred(formats, spellings, std::identity{});
    }

    const Format* preferredFormat(const FormatList& formats,
        const std::span<const std::string_view> spellings)
    {
        return findPreferred(formats, spellings, toUtf8);
    }

    Format PlainText::format()
    {
        return Format::Of(StandardFormat::Text);
    }

    Format FileList::format()
    {
        return Format::Of(StandardFormat::Files);
    }

    Format Png::format()
    {
#ifdef _WIN32
        return Format::Custom(L"PNG");
#else
        return Format::Custom(L"image/png");
#endif
    }

    Format Picture::format()
    {
        return Format::Of(StandardFormat::Picture);
    }
}
