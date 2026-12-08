export module PascalScripts_App.ScriptFolderPage;

import ClaFi.Documents.Folder;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;

import ClaFi.Controls.DropList;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.SearchBox;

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

    export class ScriptFolderPage : public Documents::DocumentsHomePage<>
    {
    public:
        template<typename... Args>
        explicit ScriptFolderPage(const CreateParams&, Args&&...);
    public:
        void startSearch();
    protected:
        void documentsRebuilt() override;
    private:
        struct ScriptFile
        {
            Documents::DocumentsFolder* folder;
            std::filesystem::path path;
            std::wstring name;
            std::wstring contents{};
        };

        struct Match
        {
            std::size_t fileIndex;
            TextRange range;
            std::size_t line;   // zero for hits in the file name
            std::size_t column;
        };
    private:
        void connectSearch();
        void restartSearch();
        void addFolder(Documents::DocumentsFolder&);
        void searchBatch();
        void searchFile(std::size_t fileIndex);
        void collectHits(std::size_t fileIndex, std::wstring_view source, bool inName);
        void showMatches(std::size_t current);
        void pickRow(std::size_t row);
        void stepHit(ScrollDirection);
        void openMatch(std::size_t index);
    private:
        static constexpr float k_searchWidth = 280.0f;
        static constexpr std::size_t k_hitsPerPage = 100;
        SearchBox& m_search{ topPanel().createRightBar<SearchBox>(
            MinSize{ k_searchWidth, 0.0f },
            MaxSize{ k_searchWidth, k_maxFloat },
            FormPlacement::BottomRight,
            DropListDismissal::ByOwner,
            TooltipText{ storageTiles() ? L"Search all script folders by file name or contents"
                : L"Search this folder by file name or contents" }
        ) };
        Searcher m_searcher{};
        std::vector<TextRange> m_ranges{};
        std::vector<ScriptFile> m_files{};
        std::size_t m_nextFile{};
        std::vector<Match> m_matches{};
        std::size_t m_currentHit{};
        bool m_listWasShown{};
        UiTimer m_searchTimer{};
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    ScriptFolderPage::ScriptFolderPage(const CreateParams& params, Args&&... args)
        :
        DocumentsHomePage{ params, std::forward<Args>(args)... }
    {
        connectSearch();
    }
}
