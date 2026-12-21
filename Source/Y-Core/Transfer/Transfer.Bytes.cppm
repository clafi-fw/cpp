export module ClaFi.Core.Transfer.Bytes;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Formats;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    // The format defines how to encode and decode its content. See Transfer#bytecodectable
    export template<typename F>
        concept HasByteCodec = IsTransferFormat<F>
            && requires (const typename F::Content& content, std::string_view bytes)
        {
            { F::toBytes(content) } -> std::same_as<std::string>;
            requires std::same_as<decltype(F::fromBytes(bytes)), typename F::Content>
                || std::same_as<decltype(F::fromBytes(bytes)), std::optional<typename F::Content>>;
        };

    export struct ByteCodec
    {
        std::string (*toBytes)(const Payload&);
        Payload (*fromBytes)(std::string_view);
    };

    // The byte codecs registered for custom transfer formats. See Transfer
    export class ByteCodecTable
    {
    public:
        [[nodiscard]] static ByteCodecTable& instance();

        void add(Format, ByteCodec);
        // Returns null for an unregistered format. See Transfer#bytecodectable
        [[nodiscard]] const ByteCodec* find(const Format&) const;
        // Lists formats in registration order.
        [[nodiscard]] FormatList registeredFormats() const;
    private:
        struct Entry
        {
            Format format;
            ByteCodec codec;
        };

        using EntryList = std::vector<Entry>;

        ByteCodecTable() = default;

        EntryList m_entries;
    };

    export template<HasByteCodec F>
        void registerByteCodec();

    // Unregistered formats carry raw bytes. A registered decoder can reject an invalid payload.
    export [[nodiscard]] std::string toBytes(const Format&, const Payload&);
    export [[nodiscard]] Payload fromBytes(const Format&, std::string_view bytes);
}

namespace ClaFi::Transfer
{
    template<HasByteCodec F>
        void registerByteCodec()
    {
        ByteCodecTable::instance().add(F::format(), ByteCodec{
            .toBytes = [](const Payload& payload) -> std::string {
                return F::toBytes(std::any_cast<const typename F::Content&>(payload));
            },
            .fromBytes = [](const std::string_view bytes) -> Payload {
                if constexpr (std::same_as<decltype(F::fromBytes(bytes)), std::optional<typename F::Content>>)
                {
                    std::optional<typename F::Content> content = F::fromBytes(bytes);
                    return content ? Payload{ std::move(*content) } : Payload{};
                }
                else
                {
                    return Payload{ F::fromBytes(bytes) };
                }
            }
        });
    }
}
