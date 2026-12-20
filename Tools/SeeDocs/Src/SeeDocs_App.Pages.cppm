export module SeeDocs_App.Pages;

import SeeDocs_App.Notes;
import SeeDocs_App.Surface;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.StdLib;

// **The reference as pages**: what a folder, a module, a type or a method says, built out of the
// surface and the notes, and rendered by whoever shows it - SeeDocs as controls, a generator
// as a file. See the README beside the project.
namespace SeeDocs_App
{
    export constexpr wchar_t k_folderSeparator = L'/';

    export [[nodiscard]] std::wstring joinFolder(std::wstring_view folder, std::wstring_view name);

    export template<typename Visit>
    void forEachFolderPrefix(std::wstring_view path, Visit visit)
    {
        std::wstring prefix;
        while (!path.empty())
        {
            const std::size_t slash = path.find(k_folderSeparator);
            const std::wstring_view name = path.substr(0, slash);
            prefix = joinFolder(prefix, name);
            visit(prefix, name);
            if (slash == std::wstring_view::npos)
                break;
            path.remove_prefix(slash + 1);
        }
    }

    export [[nodiscard]] constexpr bool hasFolderPrefix(const std::wstring_view path,
        const std::wstring_view folder)
    {
        return path.size() > folder.size() && path.starts_with(folder)
            && path[folder.size()] == k_folderSeparator;
    }

    export [[nodiscard]] constexpr bool standsUnder(const std::wstring_view path,
        const std::wstring_view folder)
    {
        return folder.empty() ? !path.empty() : hasFolderPrefix(path, folder);
    }

    export [[nodiscard]] const ClaFi::Syntax::Language& lexerOf(SourceLanguage);

    // How a run of a page's words is set.
    export enum class RunStyle
    {
        Plain,
        Code,      // a name, a type or a signature
        Path,      // a file's or a folder's, as code in the spot ink
        Muted,
        Bold
    };

    // A run of words, and the page it links to where it names one.
    export struct Run
    {
        std::wstring text;
        RunStyle style{ RunStyle::Plain };
        // A folder's path, a type named in a text, or what moduleLink and its kin spell.
        std::wstring link;
    };

    export using Runs = std::vector<Run>;
    export using Cells = std::vector<Runs>;

    export constexpr std::wstring_view k_noHint = L"no hint";   // where a hint can be typed in
    export constexpr std::wstring_view k_boldMark = L"**";   // what a note sets words bold between
    export constexpr wchar_t k_codeMark = L'`';   // what a note sets words in code between

    // The prose of a note, as its lines read.
    export enum class BlockKind
    {
        Paragraph,
        SubHeading,
        Code,          // lines set as written
        Bullets        // one entry per item
    };

    // One block of prose. The words are in runs, lines or items as the kind says.
    export struct Block
    {
        BlockKind kind{ BlockKind::Paragraph };
        Runs runs;                  // Paragraph, SubHeading
        std::vector<Runs> lines;    // Code
        std::vector<Runs> items;    // Bullets
    };

    export using Blocks = std::vector<Block>;

    // The words a note gives a declaration: where they come from, and the prose.
    export struct Excerpt
    {
        std::wstring source;   // the note's file and heading, and the mark of a match by name
        Reference from;        // the note and the section the words are read from
        bool byName{ false };  // the section is named after the declaration, no See reaching it
        Blocks blocks;
        // Where the page shows the section in full, named - empty for the one above; none for here.
        std::optional<Runs> shownAt;
    };

    // A file and line of the sources, and the language an editor opens the file as.
    export struct SourcePlace
    {
        Place place;
        SourceLanguage language{ SourceLanguage::Cpp };
    };

    // One fact of a page's head: what it is called and what it says.
    export struct Fact
    {
        std::wstring label;
        Runs value;
        std::wstring fullValue;   // a path value written whole, for the hint and the editor
        std::filesystem::path file;   // the source file, without its line number
        std::optional<SourcePlace> source;   // what an editor opens for it; none for most facts
        std::optional<std::filesystem::path> folder;   // what the desktop's file manager opens
    };

    export using Facts = std::vector<Fact>;

    // A column of a table: its name, and whether it takes the room the others leave.
    export struct TableColumn
    {
        std::wstring name;
        bool fills{ false };
        bool hint{ false };   // the rows' hints stand in it
        std::size_t maxLines{ 0 };   // the most lines a cell shows, every line at zero
    };

    export using TableColumns = std::vector<TableColumn>;

    // What a page is about, which is what its title is marked with.
    export enum class PageKind
    {
        Projects,   // the root, listing the projects open
        Project,    // a project's home
        Folder,     // a folder of sources
        List,       // a folder's controls, types, functions, modules or folders, at every depth
        Module,     // a module or a header
        Type,
        Member,     // a method, a function or a constant
        Search,     // what holds the words a search was given
        Options,    // a project's options
        Sidebar,    // a project's sidebar
        Category,   // a category of the sidebar, listing its items
        Content,    // a page of the project's own, from the sidebar
        AllTheApis  // the sidebar's item holding the folders: what the home said of them
    };

    // The mark of a command that opens no page - the application menu's mark for the same command.
    export enum class CommandMark
    {
        NewProject,
        Open
    };

    // What a page offers whoever shows it - SeeDocs as a button, a generator not at all: the
    // button's caption, its tooltip, and what it is about, which the shower spelled and reads back.
    export struct Command
    {
        std::wstring text;
        std::wstring tooltip{};
        std::wstring target{};
        std::wstring link{};   // a page the button opens as a link of the page, asking nothing
        std::optional<PageKind> pageKind{};   // the kind of page the link opens, which marks it
        std::optional<CommandMark> mark{};   // where no page kind marks it
        bool opensWindow{ false };   // the command opens a window of its own
    };

    export using Commands = std::vector<Command>;

    // A row of a table: its cells, the type it stands for where it does, what the first cell's
    // tooltip shows where it has one, the note the declaration's comment references, the comment
    // the row's hint is read from, and what the row offers at its end.
    export struct TableRow
    {
        Cells cells;
        // Words set at a cell's end, by its index - a type's kind, the type handing a default.
        Cells qualifiers;
        const Type* type{ nullptr };
        // The kind of page the first cell opens, which marks the cell where no type does.
        std::optional<PageKind> pageKind;
        Runs tooltip;   // a method's signature, set as code
        SourceLanguage language{ SourceLanguage::Cpp };   // what the tooltip's code is written in
        std::optional<Excerpt> excerpt;
        std::optional<CommentSite> site;
        std::optional<Command> command;
        // What a url names the row by: a member's name, else what the first cell says.
        std::wstring anchor;
    };

    export using TableRows = std::vector<TableRow>;

    export struct FootnoteHome
    {
        std::wstring note;
        std::wstring after;   // an anchor; empty for the note's end
        std::wstring owner;   // the declaring type; empty on a folder's or a module's page
    };

    // Where a group's label stands: over its rows, or beside them in the table's group column.
    export enum class LabelPlacement
    {
        Above,
        Beside
    };

    // Rows under one label, which heads them or stands beside them in the table's group column;
    // a group with no label is the table's plain run of rows.
    export struct TableGroup
    {
        Runs label;
        Runs tooltip;   // the label in full, where the label is short for it
        std::optional<PageKind> pageKind;   // the kind of page the label opens, which marks it
        // The type whose members the rows are, as the label spells it; empty for the page's own.
        std::wstring owner;
        std::optional<FootnoteHome> footnoteHome;   // where new notes for inherited rows belong
        LabelPlacement placement{ LabelPlacement::Above };
        bool folded{ false };   // the rows start folded away under the label
        TableRows rows;
        std::vector<TableGroup> groups;   // under the rows, each headed by its own label
        [[nodiscard]] std::size_t rowCount() const;   // the rows under it at every level
    };

    export using TableGroups = std::vector<TableGroup>;

    export struct Table
    {
        TableColumns columns;
        std::wstring groupColumn;   // where a label placed beside its rows stands; empty for none
        bool header{ true };        // whether the columns are named over the rows
        bool takesFootnotes{ false };   // a row may be given a footnote, set under the table
        bool rearrangeable{ false };    // the rows may be carried about; the page says their order
        bool hintTakesEmptyCells{ false };   // a row's hint runs over the empty cells before it
        TableGroups groups;
        [[nodiscard]] std::size_t rowCount() const;   // at every level
    };

    // A branch of a tree: its words, the type it names where the surface has one, and what
    // hangs under it.
    export struct Branch
    {
        Runs text;
        const Type* type{ nullptr };
        std::vector<Branch> children;
    };

    export using Branches = std::vector<Branch>;

    // A declaration on a method's, a function's or a constant's page: its code, hint and note.
    export struct Signature
    {
        Runs code;         // code runs, a type the surface has a page for linked
        SourceLanguage language{ SourceLanguage::Cpp };   // what the code is written in
        Runs lead;         // the hint; none where it stands under the page's title
        std::optional<Excerpt> excerpt;   // where the comment references a note
        std::optional<CommentSite> site;  // the comment the hint is read from
    };

    export using Signatures = std::vector<Signature>;

    export enum class SectionKind
    {
        Note,
        Tree,
        Table,
        Signature   // declarations, under an access label the C++ way - public: - where one applies
    };

    // One section of a page: its heading, and the note, tree, table or signatures it holds as
    // the kind says.
    export struct Section
    {
        SectionKind kind{ SectionKind::Table };
        Runs heading;   // none for a table standing on the page without an expander
        std::wstring tooltip;   // over the heading: what the section holds, counted; empty for none
        std::filesystem::path tooltipFile;   // the note named before the heading in its tooltip
        Excerpt excerpt;
        Branches branches;
        bool treeOpen{ false };   // whether the tree's nodes start open
        Table table;
        Signatures signatures;
    };

    export using Sections = std::vector<Section>;

    export using TypeList = std::vector<const Type*>;
    export [[nodiscard]] TypeList resolvedBasesOf(const Surface&, const Type&);

    // A base on a type's way up, with the types standing on it and its own bases.
    export struct BaseNode
    {
        Runs text;                     // the base as spelled, linked where the surface has its page
        std::wstring spelling;         // text as plain words
        const Type* type{ nullptr };   // what it names; null for a base the surface does not have
        TypeList derived;              // the public types standing directly on it, in reading order
        const Type* from{ nullptr };   // the one of them the way up came through last
        std::vector<BaseNode> bases;   // a base each, the ways up parting where there are several
        bool repeated{ false };        // the base stands more than once on the tree
        bool basesLeftOut{ false };    // its bases stand under another of its crumbs, not here
    };

    export using BaseNodes = std::vector<BaseNode>;

    export struct Page
    {
        PageKind kind{ PageKind::Member };
        const Surface* surface{ nullptr };   // what the page is read from; null over several
        const Type* type{ nullptr };   // the type the page is about, or the method's
        Runs scope;     // before the title, in its style - a method's type and ::
        std::wstring title;
        Runs badges;    // what the title is - the kind, control, template
        // Under the title: the C++ way, a colon before an enum's base or an equals sign before
        // what an alias stands for, or the folder a list stands under.
        std::vector<Runs> titleLines;
        BaseNodes bases;   // a class's ways up, under the title lines
        Runs lead;      // the hint
        std::optional<CommentSite> leadSite;   // the comment the lead is read from
        Facts facts;
        Sections sections;
        std::optional<FootnoteHome> footnoteHome;   // none where no note takes one
        Commands titleCommands;   // in a row of their own under the title
        Commands commands;   // at the head's right end
    };

    // One exported name per module. Keep every declaration in source order for qualified lookups.
    export struct FunctionGroup
    {
        std::vector<const FreeFunction*> overloads;
        std::size_t lead{};
        [[nodiscard]] const FreeFunction& leading() const { return *overloads[lead]; }
        [[nodiscard]] const std::wstring& name() const { return leading().function.name; }
    };
    export using VariableList = std::vector<const Variable*>;

    // One module of a folder: its types, controls first, its functions and constants as declared.
    export struct ContentsModule
    {
        std::wstring name;        // the module's full name, a header's path
        std::wstring shownName;   // what a reader sees: the full name, a header's file name
        std::wstring folder;      // the path of the folder it stands in
        bool header{ false };
        TypeList types;
        std::vector<FunctionGroup> functions;
        VariableList constants;

        [[nodiscard]] const FunctionGroup* functionNamed(std::wstring_view name) const;
    };

    export using ContentsModules = std::vector<ContentsModule>;

    // One folder with modules in it: its path under the root, folder by folder with a slash, and
    // the modules whose exports stand in it. The root itself has the empty path.
    export struct ContentsFolder
    {
        std::wstring path;
        std::wstring name;        // the folder's own name, as a reader sees it
        ContentsModules modules;
    };

    export using ContentsFolders = std::vector<ContentsFolder>;

    // The table of contents: what the tree exports, by folder and module, in reading order.
    export [[nodiscard]] ContentsFolders contentsOf(const Surface&);

    // What a row of the contents tree names.
    export enum class ContentsRowKind
    {
        Folder,
        Module,
        Type
    };

    // A row of the contents tree: what it names, the row it stands under, and the rows under it.
    export struct ContentsRow
    {
        ContentsRowKind kind{ ContentsRowKind::Folder };
        std::wstring_view folder;   // the path of the folder it stands in; a folder's own
        const ContentsModule* module{ nullptr };
        const Type* type{ nullptr };
        std::optional<std::size_t> parent{};   // none for a row at the top
        std::vector<std::size_t> children{};   // in reading order
    };

    export using ContentsRows = std::vector<ContentsRow>;
    export using RowIndexes = std::vector<std::size_t>;

    // **The contents as a tree**: the folders, each holding the folders under it before its
    // modules, and each module the types it exports. Made once over the contents it views, which
    // stand for as long as it does, and read by every view of them.
    export class ContentsTree
    {
    public:
        ContentsTree() = default;
        explicit ContentsTree(const ContentsFolders&);
        ContentsTree(const ContentsTree&) = delete;
        ContentsTree& operator=(const ContentsTree&) = delete;
        ContentsTree(ContentsTree&&) = default;
        ContentsTree& operator=(ContentsTree&&) = default;
    public:
        [[nodiscard]] const ContentsRows& rows() const { return m_rows; }
        [[nodiscard]] const RowIndexes& top() const { return m_top; }   // the rows at the root
        [[nodiscard]] bool empty() const { return m_rows.empty(); }
        // The row of the nearest one named: the type, else the module, else the folder - the
        // root's empty folder names none.
        [[nodiscard]] std::optional<std::size_t> rowOf(std::wstring_view folder,
            const ContentsModule*, const Type*) const;
        [[nodiscard]] std::optional<std::size_t> folderRow(std::wstring_view path) const;
        // The row of the module a link names, else of the one module going by the name.
        [[nodiscard]] std::optional<std::size_t> moduleRow(std::wstring_view spelling) const;
    private:
        // The folder's row, made with every folder above it that is not there yet.
        std::size_t addFolder(std::wstring_view path);
        std::size_t addRow(ContentsRow);
    private:
        ContentsRows m_rows{};
        RowIndexes m_top{};
        std::unordered_map<std::wstring, std::size_t> m_folders{};   // its keys are what rows view
        std::unordered_map<const void*, std::size_t> m_named{};      // a module's or a type's
        std::unordered_map<std::wstring, std::size_t> m_modules{};   // by the module's link
        // By the module's name, none for a name modules in several folders go by.
        std::unordered_map<std::wstring_view, std::optional<std::size_t>> m_moduleNames{};
    };

    // The last folder of a path - the folder's own name; the root's is empty.
    export [[nodiscard]] std::wstring folderNameOf(std::wstring_view path);
    // The folders with modules standing under this path at any depth, in reading order; every
    // one but the root's own for the root.
    export [[nodiscard]] ContentsFolders foldersUnder(const ContentsFolders&,
        std::wstring_view path);
    // The folder a file of the surface stands in, as a path under the root.
    export [[nodiscard]] std::wstring folderOf(std::wstring_view relativeFile);
    // A path in a project's tree as a page writes it: under the project's name.
    export [[nodiscard]] std::wstring treePath(std::wstring_view projectName,
        std::wstring_view path);

    // Where a page's paths start: the project for a path in its tree, the folders for a whole one.
    export struct PathRoots
    {
        std::wstring project;   // the project's name
        SourceRoots folders;    // the sources' folders, a root each
    };

    // A folder's page: its source, what stands under it at every depth counted and linked to its
    // lists, the folders directly under it as the tree lists them, then its own modules' exports.
    export [[nodiscard]] Page folderPage(const Surface&, Notes&, const ContentsFolders&,
        std::wstring_view path, const PathRoots&);
    // The page of the tree's root: what a folder's page says of the root, where it holds any.
    export [[nodiscard]] Page homePage(const Surface&, Notes&, const ContentsFolders&,
        std::wstring_view title);

    // What a folder's list holds: every one of the kind standing under the folder, at any depth.
    export enum class ListKind
    {
        Controls,
        Types,
        Functions,
        Modules,
        Folders
    };

    // The segment a list's url ends with: a dot ahead of the kind, as no folder or module is named.
    export [[nodiscard]] std::wstring_view listSegment(ListKind);
    export [[nodiscard]] std::optional<ListKind> listKindOf(std::wstring_view segment);
    export [[nodiscard]] std::wstring_view listTitle(ListKind);   // Controls, Types and so on
    // The link to a folder's list: the folder's path, a slash, the list's segment.
    export [[nodiscard]] std::wstring listLink(std::wstring_view path, ListKind);

    // The folder and the list a list link names, the folder a view into the link.
    export struct ListLink
    {
        std::wstring_view folder;
        ListKind kind{ ListKind::Controls };
    };

    // A link cut at its last slash; nothing for one naming no list.
    export [[nodiscard]] std::optional<ListLink> readListLink(std::wstring_view link);
    // A folder's list, by name, as long as the figure its holds row counts it with, under the
    // folder's path - the project's name for the root's. See README
    export [[nodiscard]] Page listPage(const Surface&, const ContentsFolders&,
        std::wstring_view path, ListKind, std::wstring_view projectName);
    export [[nodiscard]] Page modulePage(const Surface&, Notes&, const ContentsFolder&,
        const ContentsModule&, const PathRoots&);
    // The page of a function the module exports, every overload of the name on it, or of a
    // constant it exports, the declaration as written.
    export [[nodiscard]] Page exportPage(const Surface&, Notes&, const ContentsFolder&,
        const ContentsModule&, std::wstring_view name, const PathRoots&);
    export [[nodiscard]] Page typePage(const Surface&, Notes&, const Type&, const PathRoots&);
    // The page of every method of the type with that name, a signature each.
    export [[nodiscard]] Page methodPage(const Surface&, Notes&, const Type&,
        std::wstring_view name, const PathRoots&);
    // The names the type's own methods stand under, one per name in declaration order: its
    // constructors and destructor in, a property's getter and setter out.
    export [[nodiscard]] std::vector<std::wstring_view> methodNames(const Type&);

    // The names a module's page lists after its types: its functions, one per name, then its
    // constants, each in the order declared.
    export [[nodiscard]] std::vector<std::wstring_view> exportNames(const ContentsModule&);

    // A declaration's hint as its row reads it: code and bold marks read, the types the surface
    // has a page for linked, and a missing one said so where the rules owe one.
    export [[nodiscard]] Runs hintRunsOf(const Surface&, const Comment&,
        std::wstring_view scope);
    export [[nodiscard]] Runs noteRunsOf(std::wstring_view text);
    export [[nodiscard]] Runs noteRunsOf(const NoteBlock&);
    export [[nodiscard]] Runs linkNames(const Surface&, const Runs&, std::wstring_view scope,
        const Names& leftOut = {});
    // A line of a note as a page reads it, with the types linked.
    export [[nodiscard]] Runs noteRunsOf(const Surface&, const std::wstring& text,
        std::wstring_view scope);

    // The link to a module's page, which no namesake shares - its folder's path before it.
    export [[nodiscard]] std::wstring moduleLink(std::wstring_view folder,
        std::wstring_view module);
    // The link to a type's page: its module's link, a slash, its qualified name.
    export [[nodiscard]] std::wstring typeLink(const Type&);
    // The link to a member's page: the type's link, ::, the member's name.
    export [[nodiscard]] std::wstring memberLink(const Type&, std::wstring_view member);
    // The link to a function's or a constant's page: the module's link, ::, the export's name.
    export [[nodiscard]] std::wstring exportLink(const ContentsModule&, std::wstring_view name);

    // The two names a member link is made of, each a view into the link.
    export struct MemberLink
    {
        std::wstring_view type;     // a type's link or qualified name, or a module's link or name
        std::wstring_view member;
    };

    // A link cut at its last ::; nothing for one holding none.
    export [[nodiscard]] std::optional<MemberLink> readMemberLink(std::wstring_view link);

    // A declaration as a tooltip shows it: code, in the language it is written in.
    export struct Preview
    {
        Runs code;
        SourceLanguage language{ SourceLanguage::Cpp };
    };

    // What a tooltip over a link to the type shows: an alias's, a struct's, a union's or an enum's
    // declaration, written as its language writes one; nothing for any other kind.
    export [[nodiscard]] std::optional<Preview> previewOf(const Surface&, const Type&);
}
