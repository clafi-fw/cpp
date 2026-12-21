module ClaFi.Tools.WhatsClip.FormatView;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.Controls.PageControl;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    void FormatView::setRepresentations(const RepresentationList& representations,
        const TextPageOptions& textOptions)
    {
        for (const Representation& representation : representations)
        {
            RepresentationPage& page = representation.createPage(pageControl(), textOptions);
            // Reached by the keys; a press opens the page and leaves the focus where it was.
            Tab& tab = tabStrip().addTabFor(page,
                Text{ representation.tabCaption },
                Padding{ 12.0f, styleMetrics(indices().tab).padding.y },
                MouseFocus::Keep
            );
            m_representationTabs.push_back(RepresentationTab{
                representation.tabCaption, &tab, &page });
        }

        selectPreferredRepresentation();
    }

    void FormatView::selectPreferredRepresentation()
    {
        if (m_representationTabs.empty())
            return;

        for (const RepresentationTab& entry : m_representationTabs)
        {
            if (!m_preferredRepresentationCaption
                || entry.tabCaption != *m_preferredRepresentationCaption)
                continue;

            entry.tab->select();
            return;
        }

        m_representationTabs.front().tab->select();
    }

    void FormatView::showClipboardFormat(Transfer::Offer& offer, const Transfer::Format& format)
    {
        m_clipboardFormat = format;
        m_pagesLoadedForOffer.clear();

        RepresentationPage* page = selectedRepresentationPage();
        if (!page)
            return;

        page->showClipboardFormat(offer, format);
        m_pagesLoadedForOffer.push_back(page);
    }

    void FormatView::loadSelectedPage(const Control* previousPage)
    {
        if (!m_clipboardFormat)
            return;

        RepresentationPage* page = selectedRepresentationPage();
        if (!page)
            return;

        if (std::ranges::find(m_pagesLoadedForOffer, page) == m_pagesLoadedForOffer.end())
        {
            // Another clipboard read can invalidate the offer passed to showClipboardFormat().
            Transfer::Offer* offer = formContext().clipboard().offer();
            if (!offer)
                return;

            page->showClipboardFormat(*offer, *m_clipboardFormat);
            m_pagesLoadedForOffer.push_back(page);
        }

        transferByteSelection(previousPage, *page);
    }

    // **The selection goes where the reader goes**, so the bytes picked in one representation are
    // the ones picked in the next. It is carried in bytes, which every representation of a format
    // is a reading of, and only from a page that read the clipboard the opened page has just read.
    void FormatView::transferByteSelection(const Control* previousPage,
        RepresentationPage& selectedPage)
    {
        const auto page = std::ranges::find(m_pagesLoadedForOffer, previousPage);
        if (page == m_pagesLoadedForOffer.end())
            return;
        if (const std::optional<ByteSelection> selection = (*page)->byteSelection())
            selectedPage.setByteSelection(*selection);
    }

    // **A view offering one representation offers no choice**, so it writes none: a handle format
    // would otherwise make Handle the presentation to browse in, and every format after it would
    // be left showing whatever it already had. The same test covers the view while it is still
    // being built, its first page arriving before there is a second to pick between.
    void FormatView::rememberSelectedRepresentation()
    {
        if (!m_preferredRepresentationCaption || m_representationTabs.size() < 2)
            return;

        const RepresentationPage* selectedPage = selectedRepresentationPage();
        for (const RepresentationTab& entry : m_representationTabs)
        {
            if (entry.page != selectedPage)
                continue;

            *m_preferredRepresentationCaption = entry.tabCaption;
            return;
        }
    }

    RepresentationPage* FormatView::selectedRepresentationPage()
    {
        return static_cast<RepresentationPage*>(currentPage());
    }
}
