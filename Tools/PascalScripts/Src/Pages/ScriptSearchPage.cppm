export module PascalScripts_App.ScriptSearchPage;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Folder;
import ClaFi.Documents.List;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Controls.Button;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Label;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export class ScriptSearchPage : public Documents::DocumentsBasePage
    {
    public:
        template<typename... Args>
        explicit ScriptSearchPage(const CreateParams&, Args&&...);
    public:
        void search(std::wstring_view query, const Documents::StorageTiles&,
            std::function<void()> selectionChanged);
        void moveToMatch(bool forward);
        void focusCurrentMatch();
        [[nodiscard]] std::wstring_view query() const { return m_query; }
        [[nodiscard]] std::size_t completedMatchCount() const
            { return m_isSearchFinished ? m_matchLocations.size() : 0; }
        [[nodiscard]] std::optional<std::size_t> currentMatchIndex() const;
        [[nodiscard]] float viewPosition() const override
        {
            return static_cast<float>(m_currentMatchIndex);
        }
    protected:
        [[nodiscard]] bool contentReady() const override { return m_isSearchFinished; }
    private:
        struct FolderMatchSummary
        {
            std::wstring historyPagePath;
            std::size_t matchCount{};
        };
        struct ScriptFile
        {
            Documents::DocumentsFolder* folder;
            std::filesystem::path fileSystemPath;
            std::wstring relativePath;
            std::wstring fullScriptText{};
            std::size_t matchCount{};
        };

        struct MatchLocation
        {
            std::size_t fileIndex;
            TextRange range;
            std::size_t lineNumber;   // Zero for matches in the relative path.
            std::size_t columnNumber;
            std::size_t lineEndOffset;
        };
    private:
        void searchNextBatch();
        void searchFile(std::size_t fileIndex);
        void appendSourceMatches(std::size_t fileIndex, std::wstring_view source,
            bool inRelativePath);
        void selectMatchByIndex(std::size_t matchIndex);
        void rebuildResultsPage(std::size_t firstMatchIndex, std::size_t pastLastMatchIndex);
        void openMatch(std::size_t matchIndex, KeyModifiers);
    private:
        static constexpr std::size_t k_matchesPerPage = 100;
        std::wstring m_query{};
        Searcher m_searcher{};
        std::vector<TextRange> m_sourceMatchRanges{};
        std::vector<ScriptFile> m_scriptFiles{};
        std::unordered_map<const Documents::DocumentsFolder*, FolderMatchSummary>
            m_folderMatchSummaries{};
        std::size_t m_nextFileIndex{};
        std::vector<MatchLocation> m_matchLocations{};
        std::size_t m_currentMatchIndex{};
        bool m_isSearchFinished{};
        std::optional<std::size_t> m_firstMatchIndexOnPage{};
        Label& m_resultsStatusLabel{ toolBar().add<Label>(L"Searching...") };
        Button& m_previousPageButton{ toolBar().add<Button>(L"Previous hits") };
        Button& m_nextPageButton{ toolBar().add<Button>(L"Next hits") };
        ScrollBox& m_resultsScrollBox{ createBody<ScrollBox>(ScrollBars::Vertical) };
        StackPanel& m_resultsPanel{ m_resultsScrollBox.createBody<StackPanel>(
            Orientation::Vertical, Padding{ 12.0f }, NavigationReach::Yes) };
        std::vector<Grids::Row*> m_pageMatchRows{};
        std::function<void()> m_onMatchSelectionChange{};
        UiTimer m_searchTimer{};
    };

    template<typename... Args>
    ScriptSearchPage::ScriptSearchPage(const CreateParams& params, Args&&... args)
        :
        DocumentsBasePage{ params, std::forward<Args>(args)... }
    {
        identifyPage(*this);
        setCurrentItem(m_resultsPanel);
        m_previousPageButton.hide();
        m_nextPageButton.hide();
        m_previousPageButton.onClick([this](ClickEvent&) {
            selectMatchByIndex(*m_firstMatchIndexOnPage - 1);
        });
        m_nextPageButton.onClick([this](ClickEvent&) {
            selectMatchByIndex(*m_firstMatchIndexOnPage + k_matchesPerPage);
        });
        onShowAnchor([this](Browser::ShowAnchorEvent& event) {
            if (event.position && *event.position >= 0.0f
                && *event.position < static_cast<float>(k_maxSize))
            {
                selectMatchByIndex(static_cast<std::size_t>(*event.position));
            }
        });
    }
}
