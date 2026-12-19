export module ClaFi.Core.Transfer.Formats;

import ClaFi.Core.Graphics.Types;
import ClaFi.StdLib;

namespace ClaFi::Transfer
{
    // **The framework's own formats**, what a paste asks for. See Transfer
    export enum class StandardFormat
    {
        Text,
        Picture,
        Files
    };

    export inline constexpr StandardFormat k_standardFormats[] = {
        StandardFormat::Text,
        StandardFormat::Picture,
        StandardFormat::Files
    };

    // **Which format**, at runtime. See Transfer
    export class Format
    {
    public:
        // Which vocabulary names it - the framework's own set, or any other. See Transfer#kind
        enum class Kind
        {
            Standard,
            Custom
        };

        [[nodiscard]] static Format Of(StandardFormat);
        [[nodiscard]] static Format Custom(std::wstring name);

        [[nodiscard]] Kind kind() const;
        // Each answers for its own kind alone. Asking the other is a precondition failure.
        [[nodiscard]] StandardFormat standard() const;
        [[nodiscard]] const std::wstring& name() const;

        bool operator==(const Format&) const = default;
    private:
        using Identity = std::variant<StandardFormat, std::wstring>;

        explicit Format(Identity);

        Identity m_identity;
    };

    // Ordered best first wherever one appears. Order is the only fidelity hint either platform
    // carries, on both the offering and the accepting side.
    export using FormatList = std::vector<Format>;

    // The first exact match, borrowed from the list. A name matches custom formats only.
    export [[nodiscard]] const Format* findFormat(const FormatList&, const Format&);
    export [[nodiscard]] const Format* findFormat(const FormatList&, std::wstring_view name);

    // Returns a matching custom format borrowed from formats, in spelling preference order.
    export [[nodiscard]] const Format* preferredFormat(const FormatList& formats,
        std::span<const std::wstring_view> spellings);
    export [[nodiscard]] const Format* preferredFormat(const FormatList& formats,
        std::span<const std::string_view> spellings);

    // What a format needs to be usable at compile time: the type its content is captured as,
    // and its runtime identity.
    export template<typename F>
        concept IsTransferFormat = requires
        {
            typename F::Content;
            { F::format() } -> std::same_as<Format>;
        };

    // Plain text, served from the platform's own text format. See Transfer
    export struct PlainText
    {
        using Content = std::wstring;
        [[nodiscard]] static Format format();
    };

    export struct FileSelection
    {
        std::vector<std::filesystem::path> paths;
        bool cut{};
    };

    export struct FileList
    {
        using Content = FileSelection;
        [[nodiscard]] static Format format();
    };

    // A PNG file under the platform's native PNG clipboard name.
    export struct Png
    {
        using Content = std::string;
        [[nodiscard]] static Format format();
    };

    // A picture as pixels, served from whichever platform format carries one best. See Transfer
    export struct Picture
    {
        using Content = Graphics::Bitmap;
        [[nodiscard]] static Format format();
    };
}
