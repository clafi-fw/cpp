module ClaFi.Tools.WhatsClip.Page;

import ClaFi.Tools.WhatsClip.EncodingPick;
import ClaFi.Tools.WhatsClip.LanguagePick;
import ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Controls.CheckBox;
import ClaFi.Controls.CodeBox;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Icons.MessageIcons;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;

import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Props;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    namespace
    {
        // What a NUL, any other control and a byte the encoding has no character for read as:
        // marks the monospace faces have a cell for.
        constexpr wchar_t k_nulStandIn = L'\u2219';
        constexpr wchar_t k_controlStandIn = L'\u25AB';
        constexpr wchar_t k_noCharacterStandIn = L'\u25CA';
        // A NUL ends the line after this much text - the least strings(1) calls a string.
        constexpr std::size_t k_minStringLength = 4;
        // How much of a format's bytes isBinary judges.
        constexpr std::size_t k_judgedBytes = 1024;

        // A text format whose block is one NUL-terminated string, and the byte width of
        // that terminator. The content is cut to the terminator before the encoding is judged.
        // The encoding is judged from the bytes, and a run of zero padding reads as the high
        // halves of UTF-16 units - so left in, the slack carries an ASCII format off to UTF-16.
        struct TerminatedText
        {
            std::wstring_view name;
            std::size_t unit;
        };

        constexpr TerminatedText k_terminatedTextFormats[] = {
            { L"CF_TEXT", 1 },
            { L"CF_OEMTEXT", 1 },
            { L"CF_UNICODETEXT", 2 },
            { L"Rich Text Format", 1 }   // by every writer and reader, not by a definition
        };

        // The width of a terminated-string format's terminator, or zero for a format whose
        // structure this viewer does not know and reads whole.
        [[nodiscard]] std::size_t terminatorWidthOf(const std::wstring_view formatName)
        {
            for (const TerminatedText& format : k_terminatedTextFormats)
            {
                if (format.name == formatName)
                    return format.unit;
            }

            return 0;
        }

        // The offset of the first wide NUL - two zero bytes on an even boundary - or the size
        // where there is none.
        [[nodiscard]] std::size_t firstWideNul(const std::string_view bytes)
        {
            std::size_t index = 0;
            while (index + 1 < bytes.size())
            {
                if (bytes[index] == '\0' && bytes[index + 1] == '\0')
                    return index;

                index += 2;
            }

            return bytes.size();
        }

        // A format's content, without the slack past its terminator. A width of one ends at the
        // first NUL byte, two at the first wide NUL; a width of zero is a format this viewer
        // cannot place the end of, so its bytes are read whole.
        [[nodiscard]] std::string_view contentOf(const std::string_view bytes,
            const std::size_t terminatorWidth)
        {
            if (terminatorWidth == 1)
                return bytes.substr(0, bytes.find('\0'));
            if (terminatorWidth == 2)
                return bytes.substr(0, firstWideNul(bytes));

            return bytes;
        }

        // The text without the run of NULs a block pads its tail with - a NUL between strings is
        // a delimiter and stays. For a format read whole, whose slack the byte reading left on.
        [[nodiscard]] std::wstring_view withoutTrailingNuls(const std::wstring_view text)
        {
            return rightTrimmedView(text, std::wstring_view{ L"\0", 1 });
        }

        // The reading cut where withoutTrailingNuls cuts its text, ending where the run began.
        void cutTrailingNuls(DecodedText& decoded)
        {
            const std::size_t keptLength = withoutTrailingNuls(decoded.text).size();
            decoded.text.resize(keptLength);
            decoded.byteStarts.resize(keptLength + 1);
        }

        // A tab counts as text; a control and a replacement character - a failed reading - do not.
        [[nodiscard]] bool isStringCharacter(const wchar_t value)
        {
            if (value == L'\t')
                return true;
            if (value < L' ' || (value >= L'\x7F' && value <= L'\x9F'))
                return false;
            return value != L'\uFFFD';
        }

        // What no text holds: a control other than the tab, the line breaks and the form feed,
        // and the replacement a failed reading leaves. The C1 controls are not counted - Latin-1
        // is the reading of last resort, and it spells a code page's quotes and dashes as them.
        [[nodiscard]] bool isBinaryCharacter(const wchar_t value)
        {
            if (value == L'\t' || value == L'\n' || value == L'\r' || value == L'\f')
                return false;
            return value < L' ' || value == L'\x7F' || value == L'\uFFFD';
        }

        // Every control but the tab and the line feed, which are laid out as themselves.
        [[nodiscard]] bool isMarkedControl(const wchar_t value)
        {
            if (value == L'\t' || value == L'\n')
                return false;
            return value < L' ' || (value >= L'\x7F' && value <= L'\x9F');
        }

        // A stand-in keeps the byte its character started at. The break after a NUL covers no
        // byte, and starts where the character after the NUL does.
        [[nodiscard]] DecodedText withControlsMarked(const DecodedText& decoded)
        {
            DecodedText result{};
            result.text.reserve(decoded.text.size());
            result.byteStarts.reserve(decoded.byteStarts.size());
            std::size_t stringLength = 0;
            for (std::size_t unitIndex = 0; unitIndex != decoded.text.size(); ++unitIndex)
            {
                const wchar_t value = decoded.text[unitIndex];
                const std::size_t byteStart = decoded.byteStarts[unitIndex];
                if (value == L'\0')
                {
                    result.appendUnit(k_nulStandIn, byteStart);
                    if (stringLength >= k_minStringLength)
                        result.appendUnit(L'\n', decoded.byteStarts[unitIndex + 1]);
                    stringLength = 0;
                }
                else
                {
                    if (isMarkedControl(value))
                        result.appendUnit(k_controlStandIn, byteStart);
                    else if (value == L'\uFFFD')
                        result.appendUnit(k_noCharacterStandIn, byteStart);
                    else
                        result.appendUnit(value, byteStart);
                    stringLength = isStringCharacter(value) ? stringLength + 1 : 0;
                }
            }

            result.finish(decoded.byteStarts.back());
            return result;
        }
    }

    // Built on first use and kept for the process, which every text built over it lives inside.
    const StyleSheet& RepresentationPage::styles()
    {
        static const StyleSheet sheet = []() {
            StyleSheet built;
            built.set(TextStyle{
                .name = std::wstring{ k_readoutStyle },
                .base = built.find(TextStyles::Body),
                .fontSize = k_readoutFontSize,
            });
            return built;
        }();
        return sheet;
    }

    // **What a page answers a read with**, and where the view is sent home. What stands under the
    // bars afterwards is a different document, so a bar left where the last one was scrolled to
    // would open this one part-way down, at a place it may not even have. Every page is read
    // through here, so one written later is carried by this rather than having to remember it.
    // **The wait shape is set here**, not left to the align pass: the read is a transfer out of
    // another process, and the caret's reading shapes the whole document before this returns.
    void RepresentationPage::show(Transfer::Offer& offer, const Transfer::Format& format)
    {
        const ScopedWaitCursor waitCursor{};
        showContent(offer, format);
        scrollToBegin();
    }

    std::optional<ByteSelection> RepresentationPage::byteSelection() const
    {
        return std::nullopt;
    }

    void RepresentationPage::writeStatus(Text&& value)
    {
        m_status.setDisplayText(std::move(value), TextRefresh::Layout);
    }

    void RepresentationPage::writeReadout(Text&& value)
    {
        // The width is stated, so a new reading moves nothing on the page: a repaint of the
        // corner is the whole of what a move costs outside the control it moved in.
        m_readout.setDisplayText(std::move(value), TextRefresh::Paint);
    }

    void RepresentationPage::setReadoutWidth(const float value)
    {
        m_readout.setFixedWidth(value);
    }

    StackPanel& RepresentationPage::cornerBars()
    {
        if (!m_cornerBars)
        {
            m_cornerBars = &m_corner.createRightBar<StackPanel>(
                Orientation::Horizontal,
                Padding{ 0.0f }
            );
        }

        return *m_cornerBars;
    }

    StackPanel& RepresentationPage::stripBars()
    {
        if (!m_stripBars)
        {
            m_stripBars = &m_strip.createRightBar<StackPanel>(
                Orientation::Horizontal,
                Padding{ 8.0f, 0.0f },
                Spacing{ 8.0f },
                VerticalAlign::Center
            );
        }

        return *m_stripBars;
    }

    std::wstring_view TextPageBody::foldingText() const
    {
        // Read a CR as whitespace. A break inserted after a NUL changes the line offsets.
        const std::wstring_view shown = text().plainText();
        if (readText && readText->size() == shown.size())
        {
            return *readText;
        }
        return shown;
    }

    TextPageBase::TextPageBase(const CreateParams& params, const PickLists& picks)
    :
        Base{ params, HostProps{ ScrollBars::Both }, BodyProps{ ReadOnly::Yes, Padding{ 12.0f } } },
        m_encodingPick{ createCornerBar<EncodingPick>(
            picks.encodings,
            k_readoutFontSize,
            FixedWidth{ k_pickWidth },
            Padding{ k_pickPaddingX, k_pickPaddingY },
            VerticalTextAnchor::Center,
            Elements::Button,
            ComboBox::OnChange{ [this](ComboBoxChangeEvent&) {
                encodingPicked();
            } }
        ) },
        m_languagePick{ createCornerBar<LanguagePick>(
            picks.languages,
            k_readoutFontSize,
            FixedWidth{ k_pickWidth },
            Padding{ k_pickPaddingX, k_pickPaddingY },
            VerticalTextAnchor::Center,
            Elements::Button,
            ComboBox::OnChange{ [this](ComboBoxChangeEvent&) {
                languagePicked();
            } }
        ) },
        // **The mark reads the box and the click writes it**: the box's own property is the
        // setting.
        m_wrapCheck{ createStripBar<CheckBox>(
            L"Wrap",
            TextFormat{ k_readoutStyle },
            Padding{ k_pickPaddingX, 0.0f },
            VerticalTextAnchor::Center,
            CheckBox::OnClick{ [this](ClickEvent&) {
                wrapClicked();
            } }
        ) },
        m_readLocale{ picks.readLocale }
    {
        setCurrentItem(body());
        m_wrapCheck.bindChoiceState([this]() {
            return body().wordWrap();
        });
        // Until a page reads bytes through it - see decode.
        m_encodingPick.hide();
        // The connections need no scope: the box and the picks are this page's own and go when
        // it does.
        body().onDetectLanguage([this](DetectLanguageEvent& event) {
            answerLanguage(event);
        });
        // Auto from the start. Safe before there is a form: the box holds no text yet, and
        // invalidate is a no-op until it stands in one.
        body().setDetectLanguage(DetectLanguage::Yes);
        // The box says when its caret came to rest and answers where it now stands; nothing polls
        // it.
        body().onCaretMove([this](CaretMoveEvent&) {
            writeCaretReadout();
        });
        writeCaretReadout();
    }

    void TextPageBase::showText(Text&& value, const Transfer::Format& format)
    {
        // Kept for the box's question, which comes when its layout takes the text and not now.
        m_formatName = nameOf(format);
        placeText(std::move(value));
    }

    void TextPageBase::showText(Text&& value)
    {
        m_formatName.clear();
        body().readText.reset();
        placeText(std::move(value));
    }

    std::optional<DecodedText> TextPageBase::decode(const std::string_view bytes,
        const Transfer::Format& format)
    {
        body().readText.reset();
        if (bytes.empty())
            return std::nullopt;

        m_encodingPick.show();
        const std::wstring name = nameOf(format);
        // The block is bigger than the string it carries: an HGLOBAL is rounded up, and past a
        // terminator sits whatever the allocation held. A terminated-string format is cut to its
        // content before the pick, so the slack sways neither the encoding it is read in nor the
        // text; any other is read whole and drops only the run of NULs its tail is padded with,
        // keeping the ones it sets between strings.
        const std::size_t terminatorWidth = terminatorWidthOf(name);
        const std::string_view content = contentOf(bytes, terminatorWidth);
        DecodedText decoded = m_encodingPick.decode(name, content);
        if (terminatorWidth == 0)
            cutTrailingNuls(decoded);
        DecodedText marked = withControlsMarked(decoded);
        body().readText = std::move(decoded.text);
        return marked;
    }

    bool TextPageBase::isBinary(const std::string_view bytes, const Transfer::Format& format) const
    {
        const std::wstring name = nameOf(format);
        if (terminatorWidthOf(name) != 0)
            return false;

        // The encoding is claimed over every byte: a claim over the cut kilobyte would be turned
        // down by the character the cut splits.
        const std::optional<EncodingEntry> encoding = m_encodingPick.detect(name, bytes);
        const std::string_view head = bytes.substr(0, k_judgedBytes);
        const std::wstring decoded = encoding ? encoding->decode(head).text : fromUtf8(head);

        // A head holding every byte ends in the block's padding; a cut one can end in part of a
        // character, which a reading answers with replacements.
        std::wstring_view text = decoded;
        if (head.size() == bytes.size())
            text = withoutTrailingNuls(text);
        else
            text = rightTrimmedView(text, L"\uFFFD");

        return std::ranges::any_of(text, isBinaryCharacter);
    }

    void TextPageBase::prepareLocale(Transfer::Offer& offer)
    {
        if (m_readLocale)
            m_readLocale(offer);
    }

    void TextPageBase::placeText(Text&& value)
    {
        body().text() = std::move(value);
        body().invalidateFormAlign();
        // The caret stood in the text before this one. Sending it back to the start announces the
        // move, and the corner is written from that announcement - see the constructor.
        body().setCaretPos(0);
    }

    // **Both numbers counted from one** - see TextLineColumn. A caret that was never placed answers
    // the start of the text, so a page nobody has clicked in reads the first character rather
    // than nothing at all.
    void TextPageBase::writeCaretReadout()
    {
        const TextLineColumn caret = body().caretLineColumn();

        Text reading{};
        reading << caret.readout();

        writeReadout(std::move(reading));
    }

    void TextPageBase::languagePicked()
    {
        const std::optional<Syntax::Language> picked = m_languagePick.pickedLanguage();
        if (picked.has_value())
            body().setLanguage(picked.value());
        else
            body().setDetectLanguage(DetectLanguage::Yes);
    }

    void TextPageBase::answerLanguage(DetectLanguageEvent& event)
    {
        // A detector trims the CR a CRLF line ends with, and would not trim its stand-in.
        const std::wstring_view text = body().readText.has_value()
            ? std::wstring_view{ body().readText.value() }
            : event.text;
        event.language = m_languagePick.detect(m_formatName, text);
    }

    void TextPageBase::wrapClicked()
    {
        body().setWordWrap(body().wordWrap() ? WordWrap::No : WordWrap::Yes);
        m_wrapCheck.invalidateState();
        // The property is read on the next pass - see WithTextLayout::syncedLayout - and a text
        // shaped to another width is another height and another longest line, which is what the
        // bars range over.
        body().invalidateFormAlign();
    }

    std::wstring TextPageBase::nameOf(const Transfer::Format& format)
    {
        return format.kind() == Transfer::Format::Kind::Custom
            ? format.name()
            : std::wstring{};
    }

    Text clipboardReadFailure(const std::error_code& error)
    {
        return error
            ? Text{ Icons::messageText(MessageIcon::Error, L"Could not read the clipboard format. "),
                errorDescription(error) }
            : Text{ ColoredText{ InkGrade::Muted, L"The clipboard did not answer for this format." } };
    }
}
