export module ClaFi.Tools.WhatsClip.TextPage;

import ClaFi.Tools.WhatsClip.Page;
import ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Controls.MessageBar;

import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Foundation;

import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    // Plain text, shown as the text it is.
    export class TextPage : public TextPageBase
    {
    public:
        TextPage(const CreateParams&, const TextPageOptions& textOptions);
    public:
        [[nodiscard]] std::optional<ByteSelection> byteSelection() const override;
        void setByteSelection(const ByteSelection&) override;
    protected:
        void showContent(Transfer::Offer&, const Transfer::Format&) override;
        void encodingSelectionChanged() override;
    private:
        void updateTextPreview();
        void showBinaryWarning();
        void decodeBinaryAsText();
        void showDecodedText(std::optional<DecodedText>&& decoded, std::size_t totalByteCount,
            std::wstring_view unitLabel);
        [[nodiscard]] std::size_t textOffsetAtOrBeforeByte(std::size_t byteBoundary) const;
        [[nodiscard]] std::size_t textOffsetAtOrAfterByte(std::size_t byteBoundary) const;
    private:
        // The text engine lays out the whole preview before its first paint.
        static constexpr std::size_t k_maxDecodeBytes = 4 * 1024 * 1024;
        static_assert(k_maxDecodeBytes <= std::numeric_limits<ByteOffsets::value_type>::max(),
            "a reading's byte starts must reach every byte read as text");
        // Binary data can decode to a single line with millions of characters.
        static constexpr std::size_t k_binaryWarningThresholdBytes = 64 * 1024;
    private:
        // Keep the prefix so changing the encoding needs no further clipboard access.
        std::string m_previewBytes{};
        std::error_code m_readError{};
        std::size_t m_totalByteCount{ 0 };
        // One byte offset per text unit, plus the offset just past the displayed text.
        ByteOffsets m_byteOffsets{};
        std::optional<Transfer::Format> m_format{};
        bool m_isLargeBinary{ false };
        bool m_awaitingDecodeConfirmation{ false };
        Controls::MessageBar& m_binaryWarning;
    };
}
