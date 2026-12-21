module ClaFi.Tools.WhatsClip.TextPage;

import ClaFi.Tools.WhatsClip.Page;
import ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Controls.CodeBox;
import ClaFi.Controls.MessageBar;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace Controls;

    TextPage::TextPage(const CreateParams& params, const TextPageOptions& textOptions)
        :
        TextPageBase{ params, textOptions },
        m_binaryWarning{ createMessageBar() }
    {
        m_binaryWarning.addAnswer(L"Read as text",
            bindEventMethod<ClickEvent>(this, &TextPage::decodeBinaryAsText));
        m_binaryWarning.hide();
    }

    // **The anchor is the end the caret is not on**, and a bare caret stands at both.
    std::optional<ByteSelection> TextPage::byteSelection() const
    {
        if (m_byteOffsets.empty())
            return std::nullopt;

        const TextSelection selection = body().selectionEndpoints();
        return ByteSelection{ m_byteOffsets[selection.anchor()], m_byteOffsets[selection.caret] };
    }

    // **Each end widens away from the other**, so a selected byte is never left out for sitting
    // part-way into a character, and a caret stands before the character its byte is in. A boundary
    // the text has no character for - the byte order mark, the slack, what the limit cut - lands on
    // the nearest end of the text.
    void TextPage::setByteSelection(const ByteSelection& selection)
    {
        if (m_byteOffsets.empty())
            return;

        const std::size_t anchorTextOffset = selection.anchorBoundary <= selection.caretBoundary
            ? textOffsetAtOrBeforeByte(selection.anchorBoundary)
            : textOffsetAtOrAfterByte(selection.anchorBoundary);
        const std::size_t caretTextOffset = selection.caretBoundary <= selection.anchorBoundary
            ? textOffsetAtOrBeforeByte(selection.caretBoundary)
            : textOffsetAtOrAfterByte(selection.caretBoundary);
        body().setSelection(anchorTextOffset, caretTextOffset);
        body().scrollIntoViewOnAlign();
    }

    // **What is on the clipboard, as text**: the format's own bytes, read in the encoding picked in
    // the corner, controls marked - see decode. Every format is a platform format here, its
    // bytes as they arrived - CF_UNICODETEXT's UTF-16 beside CF_TEXT's ANSI - so every one
    // goes through the pick. The framework's rich text comes out as the ClaFi it travels as,
    // and a format for which no encoding is right comes out as replacement characters -
    // itself an answer, saying this is not text, go and look at the bytes.
    void TextPage::showContent(Transfer::Offer& offer, const Transfer::Format& format)
    {
        m_format = format;
        // The code page a code-page reading uses is the clipboard's, not this machine's - resolve
        // it from CF_LOCALE before decoding.
        resolveClipboardCodePages(offer);
        // Kept up to the limit only, so a screenshot's megabytes go with this scope.
        const std::string bytes = offer.readBytes(format);
        m_readError = offer.readError();
        m_totalByteCount = bytes.size();
        m_previewBytes.assign(bytes, 0, k_maxDecodeBytes);
        m_isLargeBinary = m_totalByteCount > k_binaryWarningThresholdBytes
            && looksBinary(m_previewBytes, format);
        m_awaitingDecodeConfirmation = m_isLargeBinary;
        updateTextPreview();
    }

    // A different text of the same bytes is a different document, so the view goes home as it
    // does for a read, and waits as it does for one.
    void TextPage::encodingSelectionChanged()
    {
        // Nothing to read again before the first read; the pick is not even in view then.
        if (!m_format)
            return;

        const ScopedWaitCursor waitCursor{};
        updateTextPreview();
        resetScrollPosition();
    }

    void TextPage::updateTextPreview()
    {
        m_binaryWarning.setVisible(m_awaitingDecodeConfirmation);
        m_byteOffsets.clear();
        if (m_awaitingDecodeConfirmation)
        {
            showBinaryWarning();
            return;
        }

        // A character the font lacks sends its line to DirectWrite, and binary bytes put one on
        // nearly every line - so those stay on cells whatever they read as.
        body().setCellFallback(m_isLargeBinary
            ? CellFallback::MissingGlyph : CellFallback::Native);
        showDecodedText(decode(m_previewBytes, *m_format), m_totalByteCount, L"bytes");
    }

    // Clear the previous preview while the warning is visible.
    void TextPage::showBinaryWarning()
    {
        Text status{};
        status << std::format(L"{} bytes", m_totalByteCount);
        setStatusText(std::move(status));

        Text question{};
        question << std::format(L"This is not a text format: it holds {} bytes of binary data. "
            L"Reading them as text can take minutes and slow the application down. "
            L"Read them anyway?", m_totalByteCount);
        m_binaryWarning.setMessage(MessageIcon::Warning, question);
        showText(Text{});
    }

    void TextPage::decodeBinaryAsText()
    {
        m_awaitingDecodeConfirmation = false;
        const ScopedWaitCursor waitCursor{};
        updateTextPreview();
        resetScrollPosition();
    }

    void TextPage::showDecodedText(std::optional<DecodedText>&& decoded,
        const std::size_t totalByteCount, const std::wstring_view unit)
    {
        Text status{};
        if (!decoded || m_readError)
            status << clipboardReadFailure(m_readError);
        else if (totalByteCount > k_maxDecodeBytes)
            status << std::format(L"{} characters, the first {} of {} {}",
                decoded->text.size(), k_maxDecodeBytes, totalByteCount, unit);
        else
            status << std::format(L"{} characters", decoded->text.size());

        setStatusText(std::move(status));

        Text report{};
        if (decoded)
        {
            report << decoded->text;
            m_byteOffsets = std::move(decoded->byteOffsets);
        }

        showText(std::move(report), *m_format);
    }

    // **Between the two units of a pair is no place in the text.** Both start at the pair's first
    // byte, and the place before the pair is the one that byte names. A break put in after a NUL
    // shares its boundary with the character after it, and the place after the break is taken.
    std::size_t TextPage::textOffsetAtOrBeforeByte(const std::size_t byteBoundary) const
    {
        const ByteOffsets::const_iterator firstPast
            = std::ranges::upper_bound(m_byteOffsets, byteBoundary);
        if (firstPast == m_byteOffsets.begin())
            return 0;

        std::size_t position = static_cast<std::size_t>(firstPast - m_byteOffsets.begin()) - 1;
        if (position != 0 && isHighSurrogate(body().text().plainText()[position - 1]))
            --position;

        return position;
    }

    std::size_t TextPage::textOffsetAtOrAfterByte(const std::size_t byteBoundary) const
    {
        const ByteOffsets::const_iterator firstAtOrPast
            = std::ranges::lower_bound(m_byteOffsets, byteBoundary);
        const std::size_t position
            = static_cast<std::size_t>(firstAtOrPast - m_byteOffsets.begin());
        return std::min(position, m_byteOffsets.size() - 1);
    }
}
