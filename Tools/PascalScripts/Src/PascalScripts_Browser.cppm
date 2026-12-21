export module PascalScripts_App.ScriptsBrowser;

import PascalScripts_App.AppIcon;
import PascalScripts_App.ScriptPage;
import PascalScripts_App.ScriptSearchPage;
import PascalScripts_App.Scripts;
import PascalScripts_App.Language;

import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Documents.Browser;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;
import ClaFi.Controls.AppButton;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.SearchBox;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export class ScriptsBrowser
        : public Documents::DocumentsBrowser<Documents::DocumentsHomePage<>, ScriptPage>
    {
    public:
        template<typename... Args>
        explicit ScriptsBrowser(const CreateParams&, Args&&...);
    protected:
        Documents::DocumentPropertiesPanel& createDocumentPropertiesPanel(Panel& parent) override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void initializePageData(Browser::PageData&) override;
        void showPage(Browser::BrowserTab&) override;
    private:
        using Base = Documents::DocumentsBrowser<Documents::DocumentsHomePage<>, ScriptPage>;
    private:
        [[nodiscard]] ScriptSearchPage* currentSearchResultsPage();
        [[nodiscard]] const Documents::StorageTile* currentStorageTile();
        void connectSearch();
        void applySearchQuery();
        void updateMatchStatus();
        void moveToMatch(bool forward);
        void showSearchSuggestions();
        void openSearchSuggestion(std::size_t itemIndex, KeyModifiers);
        void selectMatchFromUrl(ScriptPage&, const Url&);
    private:
        SearchBox& m_searchBox{ createCrumbBarEnd<SearchBox>(
            MinSize{ 180.0f, 0.0f }, MaxSize{ 300.0f, k_maxFloat },
            FormPlacement::BottomRight, KeyModifiers{ .alt = true }
        ) };
        std::vector<Url> m_suggestionUrls{};
        ScopedEventConnection m_caretMoveConnection{};
        ScopedEventConnection m_showAnchorConnection{};
    };

    template<typename... Args>
    ScriptsBrowser::ScriptsBrowser(const CreateParams& params, Args&&... args)
        :
        Base{ params, std::forward<Args>(args)... }
    {
        appButton().onDrawIcon(AppIcon::drawIcon);
        connectSearch();
        const ScriptsFolder& scripts = static_cast<const ScriptsFolder&>(folder());
        const std::wstring_view caption = scripts.language().windowTitle();
        if (!caption.empty())
        {
            form().setWindowTitle(caption);
        }
    }
}
