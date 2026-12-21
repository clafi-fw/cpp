export module SeeDocs_App.Search;

import SeeDocs_App.Notes;
import SeeDocs_App.Pages;
import SeeDocs_App.Surface;

import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

// **What a search finds in a project**: the names its surface carries, ranked against what is
// typed, and the hints and the footnote sections holding the words. See the README beside the
// project.
namespace SeeDocs_App
{
    // What a name a search can find stands for, in the order a kind is ranked.
    export enum class NameKind
    {
        Type,
        Folder,
        Module,
        Function,
        Constant,
        Property,
        Event,
        Method,
        Field,
        Member     // an enum's
    };

    // The displayed name and the additional names indexed for the same result.
    export struct NamedEntry
    {
        NameKind kind{ NameKind::Type };
        std::wstring_view kindLabel;
        std::wstring name;      // the displayed name, such as an event alias
        Names alternateNames;   // event type and method names, folder paths or module names
        std::wstring owner;    // what a two-part query's first part is found in
        std::wstring scope;    // where the names its hint holds are read
        const Type* type{ nullptr };               // the type, or a member's
        const ContentsModule* module{ nullptr };   // where it is declared; null for a folder
        const FunctionGroup* function{ nullptr };   // all owners of one exported name
        std::wstring folder;   // the path of the folder it stands in, or a folder's own
        const Comment* comment{ nullptr };         // where its hint is read from; null for none
        std::wstring link;     // what a page links it by
        bool hasDuplicateName{ false };
    };

    export using NamedEntries = std::vector<NamedEntry>;

    // A match on an alternate name may have no range in the displayed name.
    export struct NameHit
    {
        const NamedEntry* entry{ nullptr };
        ClaFi::NameMatchRank rank{ ClaFi::NameMatchRank::Substring };
        std::optional<ClaFi::TextRange> range{};
    };

    export using NameHits = std::vector<NameHit>;

    // The declaration a footnote section belongs to, by its place among the index's entries.
    using FootnoteOwnerIndices = std::unordered_map<std::wstring, std::size_t>;

    // Every name a search can find in a project - its folders, modules, types and their members,
    // functions and constants - in the tree's own order, and what each footnote section belongs to.
    export class SearchIndex
    {
    public:
        SearchIndex() = default;
        SearchIndex(const Surface&, const ContentsFolders&);
    public:
        [[nodiscard]] const NamedEntries& entries() const { return m_entries; }
        // The names holding the query, best first, as many as the limit takes. See README
        [[nodiscard]] NameHits findNames(std::wstring_view query,
            std::size_t limit = ClaFi::k_maxSize) const;
        // The declaration the section's heading names, else the first whose See reaches it.
        [[nodiscard]] const NamedEntry* footnoteOwner(std::wstring_view note,
            const NoteSection&) const;
    private:
        void addFolders(const ContentsFolders&);
        void addModule(const Surface&, const ContentsFolder&, const ContentsModule&);
        void addType(const Surface&, const ContentsFolder&, const ContentsModule&, const Type&);
        void addEntry(NamedEntry);
        void indexFootnoteOwner(const NamedEntry&, std::size_t index);
        void markDuplicateNames();
        // Exact matches for the owner in a two-part query, including their base types.
        [[nodiscard]] std::unordered_set<const Type*> matchingTypesAndBases(
            const ClaFi::Searcher& owner) const;
    private:
        std::unordered_map<const Type*, TypeList> m_baseTypesByType;
        NamedEntries m_entries{};
        FootnoteOwnerIndices m_ownersByReference{};   // keyed by note and anchor
        FootnoteOwnerIndices m_ownersByHeading{};
    };

    // A project searched: what its name is, what is read in it, and the folder searched.
    export struct SearchedProject
    {
        std::wstring_view name;
        const Surface* surface{ nullptr };
        Notes* notes{ nullptr };
        const SearchIndex* index{ nullptr };
        std::wstring_view folder;   // with every folder under it; empty for the whole project
        std::wstring home;   // the url of its home, which a search of the whole project links to
    };

    export using SearchedProjects = std::vector<SearchedProject>;

    // Resolves a project link for the search results page.
    export using SearchLinkResolver = std::function<std::wstring(std::size_t project,
        std::wstring_view link)>;

    // The page of what the projects hold of the words: the names by kind, then the hints and the
    // footnote sections holding them, a group per project where there are several. See README
    export [[nodiscard]] Page searchPage(const SearchedProjects&, std::wstring_view query,
        const SearchLinkResolver& resolveLink);

    // The words a page bands for a query: its two parts where it has two, else the query whole.
    export [[nodiscard]] std::wstring highlightQuery(std::wstring_view query);
}
