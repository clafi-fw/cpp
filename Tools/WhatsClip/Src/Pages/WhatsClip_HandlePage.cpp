module ClaFi.Tools.WhatsClip.HandlePage;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Foundation;

import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    namespace
    {
        // **What the number is worth**, on the page rather than left for a reader to assume.
        constexpr std::wstring_view k_handleNote = L"";
            //L"A handle names an object rather than an address, and no bytes traveled for this "
            //L"format. The value is the one this read was handed - the clipboard hands each reader "
            //L"its own, and it was void again the moment the read was done with it.";

        // A platform format whose entry is a handle: its name, the type the handle is of, and what
        // the object is.
        struct HandleFormat
        {
            std::wstring_view name;
            std::wstring_view handleType;
            std::wstring_view objectDescription;
        };

        // **Windows spellings**, since Windows is the platform that offers an object where the
        // other offers a pipe. A metafile picture is not among them: its entry is memory holding
        // the handle, and memory is bytes like anything else.
        constexpr HandleFormat k_handleFormats[] = {
            { L"CF_BITMAP", L"HBITMAP", L"a GDI bitmap" },
            { L"CF_PALETTE", L"HPALETTE", L"a GDI palette" },
            { L"CF_ENHMETAFILE", L"HENHMETAFILE", L"an enhanced metafile" }
        };

        [[nodiscard]] const HandleFormat* findHandleFormat(const Transfer::Format& format)
        {
            if (format.kind() != Transfer::Format::Kind::Custom)
                return nullptr;

            for (const HandleFormat& handleFormat : k_handleFormats)
            {
                if (handleFormat.name == format.name())
                    return &handleFormat;
            }

            return nullptr;
        }

        [[nodiscard]] std::wstring formatHandleHex(const std::uint64_t handleValue)
        {
            if (handleValue <= 0xFFFFFFFFull)
                return L"0x" + toHex(static_cast<std::uint32_t>(handleValue), false);
            return L"0x" + toHex(handleValue, false);
        }
    }

    HandlePage::HandlePage(const CreateParams& params)
        :
        HandlePageBase{
            params,
            HostProps{ ScrollBars::Both },
            BodyProps{ ReadOnly::Yes, WordWrap::Yes, Padding{ 12.0f } }
        }
    {
        setCurrentItem(body());
    }

    bool HandlePage::carriesHandle(const Transfer::Format& format)
    {
        return findHandleFormat(format) != nullptr;
    }

    // A zero handle indicates that the clipboard read failed.
    void HandlePage::showContent(Transfer::Offer& offer, const Transfer::Format& format)
    {
        const HandleFormat* handleFormat = findHandleFormat(format);
        const std::uint64_t handleValue = offer.readHandle(format);
        const bool readSucceeded = handleFormat && handleValue;

        Text status{};
        if (readSucceeded)
        {
            status << L"A handle to ";
            status << handleFormat->objectDescription;
            status << L" - this format carries no bytes.";
        }
        else
        {
            status << clipboardReadFailure(offer.readError());
        }

        setStatusText(std::move(status));

        Text handleText{};
        if (readSucceeded)
        {
            handleText << StyledText{ TextStyles::Code, handleFormat->handleType, L"  ",
                formatHandleHex(handleValue) };
            handleText << L"\n\n";
            handleText << ColoredText{ InkGrade::Muted, k_handleNote };
        }

        body().setDisplayText(std::move(handleText), InvalidationScope::Layout);
        // Nothing on this page reads where the caret is, but a selection left in the last value
        // would paint over this one.
        body().setCaretPos(0);
    }
}
