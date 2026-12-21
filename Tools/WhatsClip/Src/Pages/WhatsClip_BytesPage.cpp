module ClaFi.Tools.WhatsClip.BytesPage;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.Controls.HexView;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Foundation;

import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Props;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{

    BytesPage::BytesPage(const CreateParams& params)
        :
        Base{
            params,
            HostProps{ ScrollBars::Both },
            BodyProps{ Padding{ 12.0f, 0.0f } }
        }
    {
        setCurrentItem(body());
        setReadoutWidth(236.0f);
        body().onSelectionChange(this, &BytesPage::updateSelectionReadout);
    }

    // A single selected byte becomes a caret before that byte. For a longer selection,
    // move the higher endpoint past its byte to preserve the direction of the selection.
    std::optional<ByteSelection> BytesPage::byteSelection() const
    {
        if (body().bytes().empty())
            return std::nullopt;

        const std::size_t anchorOffset = body().anchorOffset();
        const std::size_t caretOffset = body().caretOffset();
        if (anchorOffset < caretOffset)
            return ByteSelection{ anchorOffset, caretOffset + 1 };
        if (caretOffset < anchorOffset)
            return ByteSelection{ anchorOffset + 1, caretOffset };

        return ByteSelection{ caretOffset, caretOffset };
    }

    void BytesPage::setByteSelection(const ByteSelection& selection)
    {
        if (selection.anchorBoundary < selection.caretBoundary)
            body().setSelection(selection.anchorBoundary, selection.caretBoundary - 1);
        else if (selection.caretBoundary < selection.anchorBoundary)
            body().setSelection(selection.anchorBoundary - 1, selection.caretBoundary);
        else
            body().setSelection(selection.caretBoundary, selection.caretBoundary);
    }

    void BytesPage::showContent(Transfer::Offer& offer, const Transfer::Format& format)
    {
        // **The bytes as they arrived.** A format this application knows would come back from
        // read() as its Content with the bytes gone, which is the whole reason readBytes exists.
        // The view borrows them, so they are held here before the span is made.
        m_bytes = offer.readBytes(format);

        body().setBytes({
            reinterpret_cast<const unsigned char*>(m_bytes.data()),
            m_bytes.size(),
        });

        // writeByteCount;
        {
            Text status{};
            if (m_bytes.empty())
                status << clipboardReadFailure(offer.readError());
            else
                status << std::format(L"{} bytes", m_bytes.size());

            setStatusText(std::move(status));
        }
    }

    void BytesPage::updateSelectionReadout()
    {
        Text reading{};
        //reading << TextStyle::Code;

        // **The offsets are the view's own spelling** - see HexView::offsetText - so the reading
        // and the left column cannot disagree about how wide an offset is. A single byte reads as
        // where it stands; a run reads as where it starts, where it ends, and how much of it
        // there is. The count is decimal against the offsets' hexadecimal, which is what its
        // unit is there to say.
        if (!body().bytes().empty())
        {
            const HexRange selection = body().selection();
            reading << body().offsetText(selection.start);
            if (selection.length > 1)
            {
                reading << L"-";
                reading << body().offsetText(selection.last());
                reading << L"  ";
                reading << std::format(L"{} bytes", selection.length);
            }
        }

        setReadoutText(std::move(reading));
    }
}
