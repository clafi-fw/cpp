module ClaFi.Tools.WhatsClip.TextPreviewPage;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.StdActions.Transfer;

import ClaFi.Controls.CodeView;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace Controls;

    namespace
    {
        // The sheet outlives each preview so the styles referenced by its text remain valid.
        [[nodiscard]] StyleSheet& previewStyleSheet()
        {
            static StyleSheet sheet{ &StyleSheet::application() };
            return sheet;
        }
    }

    TextPreviewPage::TextPreviewPage(const CreateParams& params, const TextPageOptions& textOptions)
        :
        TextPageBase{ params, textOptions },
        m_defaultTextFormat{ body().textFormat() ? *body().textFormat() : TextFormat{} }
    {
    }

    // **The words as they would be drawn**, out of whichever format the preview was read from. Both
    // readings are decoded before they arrive - the framework's own rich text as a Text with its
    // runs, a standard text as the string it is - so the encoding pick never appears here and
    // the language is the text's own.
    //
    // **The framework's rich text draws as it did where it was copied**: over the styles carried
    // beside it, which stand over the application's of the same name, and in the format of the
    // control it was copied from - none where that control had none.
    void TextPreviewPage::showContent(Transfer::Offer& offer, const Transfer::Format& format)
    {
        std::optional<Text> importedText;
        std::size_t importedStyleCount = 0;
        TextFormat previewTextFormat = m_defaultTextFormat;
        Transfer::Payload payload{};
        std::error_code error;
        if (format == Transfer::ClaFiText::format())
        {
            const std::optional<StyleSheet> importedStyles =
                Transfer::readContent<Transfer::ClaFiStyleSheet>(offer);
            if (importedStyles.has_value())
            {
                importedStyleCount = importedStyles->namedStyleCount();
                previewStyleSheet().replaceNamedStylesFrom(importedStyles.value());
            }
            importedText = Transfer::readStyledText(offer, &previewStyleSheet(), importedStyles);
            error = offer.readError();
            const std::optional<TextFormat> copiedFormat =
                Transfer::readContent<Transfer::ClaFiTextFormat>(offer);
            previewTextFormat = copiedFormat.value_or(TextFormat{});
        }
        else
        {
            payload = offer.read(format);
            error = offer.readError();
        }
        const Text* richText = importedText.has_value()
            ? &importedText.value() : std::any_cast<Text>(&payload);
        const std::wstring* plainText = std::any_cast<std::wstring>(&payload);

        Text status{};
        if (richText)
        {
            status << std::format(L"{} characters, {} runs", richText->plainText().size(),
                richText->runCount());
            if (importedStyleCount)
                status << std::format(L", {} carried {}", importedStyleCount,
                    importedStyleCount == 1 ? L"style" : L"styles");
        }
        else if (plainText)
        {
            status << std::format(L"{} characters", plainText->size());
        }
        else
        {
            status << clipboardReadFailure(error);
        }

        setStatusText(std::move(status));

        // Copying the rich text preserves its reference to the preview style sheet.
        Text previewText{};
        if (richText)
            previewText = *richText;
        else if (plainText)
            previewText << *plainText;

        body().setTextFormat(previewTextFormat);
        showText(std::move(previewText));
    }
}
