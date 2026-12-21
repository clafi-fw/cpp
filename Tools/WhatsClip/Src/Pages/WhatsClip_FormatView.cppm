export module ClaFi.Tools.WhatsClip.FormatView;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.Base.StackBase;

import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace Controls;

    // **Everything the viewer knows about one format**, which is what a tab in the strip down the
    // left opens. Its own tabs are the representations - the same content read a different way -
    // and only the one on top is ever read.
    export class FormatView : public TabbedBox
    {
    public:
        template<typename... Args>
        explicit FormatView(const CreateParams&, Args&&...);
    public:
        // One tab per representation, in the order given, the preferred one open. Called once,
        // when the format is first seen. The lists go to the pages that pick.
        void setRepresentations(const RepresentationList&, const TextPageOptions& textOptions);
        // The views share a preferred tab caption. Bind it before creating the tabs.
        void bindPreferredRepresentation(std::wstring_view& preferredName)
            { m_preferredRepresentationCaption = &preferredName; }
        // Fall back to the first representation if the preferred one is unavailable.
        void selectPreferredRepresentation();
        // Load the selected page now and the others when the user selects them.
        void showClipboardFormat(Transfer::Offer&, const Transfer::Format&);
    private:
        // A representation as this view holds it: the word on its tab, the tab, and the page it
        // opens.
        struct RepresentationTab
        {
            std::wstring_view tabCaption;
            Tab* tab;
            RepresentationPage* page;
        };

        using RepresentationTabList = std::vector<RepresentationTab>;
        using PageList = std::vector<RepresentationPage*>;
    private:
        // Reads the open page unless it has read this clipboard, then carries the selection over.
        void loadSelectedPage(const Control* previousPage);
        // Transfer the selection only if both pages have loaded the same clipboard data.
        void transferByteSelection(const Control* previousPage, RepresentationPage& selectedPage);
        // A format with just one representation leaves the shared choice unchanged.
        void rememberSelectedRepresentation();
        // Every page in this control was put there by setRepresentations, so the only thing the
        // page control can be showing is one of them.
        [[nodiscard]] RepresentationPage* selectedRepresentationPage();
    private:
        // Filled once, by setRepresentations.
        RepresentationTabList m_representationTabs{};
        // Owned by whoever owns the views, and null until it says so.
        std::wstring_view* m_preferredRepresentationCaption{ nullptr };
        // Tab selection can change before the first offer arrives.
        std::optional<Transfer::Format> m_clipboardFormat{};
        PageList m_pagesLoadedForOffer{}; // Cleared on each new offer.
    };


//-----------------------------------------------------------------------------


    // The tabs go across the **top**: the format strip already runs down the left, and a second
    // vertical strip beside it would read as one list of two kinds of thing.
    template<typename... Args>
    FormatView::FormatView(const CreateParams& params, Args&&... args)
        :
        TabbedBox{
            params,
            TabPlacement::Top,
            // TabLineThickness{ Thickness::Bold },
            TabViewMode::ToolButton,
            Padding{ 0.0f },
            std::forward<Args>(args)...
            }
    {
        // A tab picked reads what it shows. The connection needs no scope: the page control is
        // this control's own member and goes when it does.
        pageControl().onCurrentItemChange([this](CurrentItemChangeEvent& event) {
            rememberSelectedRepresentation();
            loadSelectedPage(event.previousItem);
        });
        pageControl().setStyle(std::nullopt);
        // A show of the view enters the open page rather than the strip above it.
        setCurrentItem(pageControl());
    }
}
