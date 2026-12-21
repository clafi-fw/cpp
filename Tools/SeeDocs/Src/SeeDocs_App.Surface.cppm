export module SeeDocs_App.Surface;

import ClaFi.StdLib;

// **What the scanner reads out of a tree**, as plain records. Nothing here knows how the records
// are found or how they are written; the scanner fills a Surface and the database and the checks
// read it.
namespace SeeDocs_App
{
    // How a tree is read. See README
    export enum class ScanMode
    {
        AnyCppAndDelphi,   // anyone's C++ or Delphi, headers included, nothing checked
        ClaFiModules       // written to the declaration routine and checked against it
    };

    // Which comments give a declaration its hint. See README
    export enum class HintFormat
    {
        AnyComment,    // every recognizable comment
        TripleSlash    // only comments opening with ///
    };

    // How a tree's comments are read into hints. See README
    export struct HintRules
    {
        HintFormat format{ HintFormat::AnyComment };
        bool seeLinks{ false };   // a See ending a comment names a footnote and leaves the hint

        [[nodiscard]] bool operator==(const HintRules&) const = default;
    };

    // One step of a scan and how long it took; a scan's steps stand in the order they ran.
    export struct ScanStep
    {
        std::wstring name;
        std::chrono::steady_clock::duration duration{};
    };
    export using ScanSteps = std::vector<ScanStep>;

    // Adds the time since its last lap to the step named; a step named again accumulates.
    export class StepClock
    {
    public:
        explicit StepClock(ScanSteps*);
        void lap(std::wstring_view step);
    private:
        ScanSteps* m_steps;
        std::chrono::steady_clock::time_point m_last;
    };

    // The language a module is written in, which its code on a page is read and colored as.
    export enum class SourceLanguage
    {
        Cpp,
        Pascal
    };

    // Where a declaration stands: a file of the surface, and a line in it, counted from one.
    export struct Place
    {
        std::size_t file{ 0 };
        std::size_t line{ 0 };
    };

    // A comment's reference to a footnote - the stem of the note, and a heading in it.
    export struct Reference
    {
        std::wstring note;
        std::wstring anchor;
    };

    // The comment a declaration carries, as written and as the database reads it.
    export struct Comment
    {
        std::vector<std::wstring> above;        // the comment lines touching the declaration
        std::optional<std::wstring> trailing;   // the comment on the declaration line
        std::size_t aboveLine{ 0 };             // where the lines above start
        std::size_t aboveWidth{ 0 };            // the widest of them, in columns
        std::size_t lineWidth{ 0 };             // the declaration line's width, comment included
        std::wstring text;                      // the words the database carries, a line apiece
        std::optional<Reference> reference;     // the See reference the words ended with
        std::size_t readAt{ 0 };                // the line a routine's body comment starts on
        bool borrowed{ false };                 // the words are a base's, the declaration has none
        [[nodiscard]] bool empty() const { return above.empty() && !trailing; }
    };

    // A declaration's comment as the surface holds it, and where the declaration stands - what a
    // writer needs to put other words in the comment's place.
    export struct CommentSite
    {
        const Comment* comment{ nullptr };
        Place place;
        std::wstring name;          // what a See with no anchor reaches the slug of
        bool opensScope{ false };   // a class, a struct or an enum, whose comment stands above
        bool readsAbove{ true };    // false for an enum member on its enum's line, which has none
    };

    export enum class Access
    {
        Public,
        Protected,
        Private,
        Published   // Delphi's public that a designer edits
    };

    // How a property line is written, which decides what the class owes it.
    export enum class PropertyForm
    {
        Declared,      // DECLARE_PROPERTY
        Writable,      // DECLARE_WRITABLE_PROPERTY
        ByReference,   // DECLARE_REF_PROPERTY
        Storage,       // DECLARE_PROPERTY_STORAGE
        BoundMember,   // BIND_PROPERTY_MEMBER
        BoundCall,     // BIND_PROPERTY_CALL
        BoundValue,    // BIND_PROPERTY_VALUE
        BoundAction,   // BIND_PROPERTY_ACTION
        Read,          // READ_PROPERTY
        Required       // REQUIRE_PROPERTY - the pack has to carry it, so there is no default
    };

    // Whether a form declares storage of its own, which the constructor then has to initialize.
    export [[nodiscard]] constexpr bool declaresStorage(const PropertyForm form)
    {
        return form == PropertyForm::Declared || form == PropertyForm::Writable
            || form == PropertyForm::ByReference || form == PropertyForm::Storage;
    }

    // A value the caller passes into the constructor pack.
    export struct Property
    {
        std::wstring name;
        std::wstring type;
        std::vector<std::wstring> accepts;   // the further types bindings on the same target take
        std::wstring defaultValue;
        std::wstring setter;                 // what a writable property names
        std::wstring target;                 // where the value lands - a member, a setter, a call
        PropertyForm form{ PropertyForm::Declared };
        std::wstring valueKind;              // what a designer shows the value as, resolved later
        bool optional{ false };              // the type is a std::optional of the kind
        Access access{ Access::Public };
        Place place;
        Comment comment;
    };

    // A value a type's constructor hands a base for a property the base declares. See README
    export struct Restatement
    {
        std::wstring type;     // the property's type, as the value's spelling names it
        std::wstring value;    // as spelled
        bool fixed{ false };   // stands after the pack, so the caller's own value loses to it
        Place place;
    };

    // An event a class raises, as DECLARE_EVENT spells it.
    export struct Event
    {
        std::wstring type;
        std::wstring alias;
        std::wstring method;
        Access access{ Access::Public };
        Place place;
        Comment comment;
    };

    // A data member.
    export struct Field
    {
        std::wstring name;
        std::wstring type;
        std::wstring value;        // the initializer, as spelled
        bool isStatic{ false };
        bool isConstant{ false };
        Access access{ Access::Public };
        Place place;
        Comment comment;
    };

    // A using-declaration naming a base's member: its constructors, or one republished.
    export struct Using
    {
        std::wstring base;   // as spelled before the last ::
        std::wstring name;
        Access access{ Access::Public };
        Place place;
        Comment comment;
    };

    export enum class FunctionKind
    {
        Function,
        Constructor,
        Destructor
    };

    // A function, member or free.
    export struct Function
    {
        std::wstring name;
        FunctionKind kind{ FunctionKind::Function };
        std::wstring signature;            // as spelled, export and the template head taken off
        std::wstring returnType;
        std::wstring templateParameters;   // what stands between the template head's brackets
        std::wstring overloadKey;          // name, parameter types and qualifiers, without argument names or defaults
        bool isStatic{ false };
        bool isVirtual{ false };
        bool isDeleted{ false };
        bool hasBody{ false };
        Access access{ Access::Public };
        Place place;
        Comment comment;
    };

    export struct EnumMember
    {
        std::wstring name;
        std::wstring value;   // the initializer, as spelled
        Place place;
        Comment comment;
    };

    export enum class TypeKind
    {
        Class,
        Struct,
        Union,
        Enum,
        Alias,
        Defined,    // a Delphi type its declaration builds - a set, an array, a procedure type
        Concept,
        Interface   // a Delphi interface
    };

    // A type the tree declares - a class with its members, an enum with its members, an alias.
    export struct Type
    {
        std::wstring name;                  // relative to the namespace - Outer::Nested when nested
        std::wstring nameSpace;
        std::wstring qualifiedName;         // nameSpace::name, the key the surface is looked up by
        TypeKind kind{ TypeKind::Class };
        std::wstring module;
        std::wstring templateParameters;
        std::vector<std::wstring> bases;    // as spelled, access and virtual taken off
        std::wstring target;                // an alias's type, a concept's constraint, an enum base
        bool scoped{ false };               // an enum declared enum class or enum struct
        bool exported{ false };
        Access access{ Access::Public };    // a nested type's, under the label it stands in
        bool isControl{ false };            // the bases reach Control or TControl, resolved later
        std::wstring folder;                // its file's folder as a path under the root
        std::vector<Property> properties;
        std::vector<Event> events;
        std::vector<Function> functions;
        std::vector<Using> usings;
        std::vector<Field> fields;
        std::vector<EnumMember> members;
        std::vector<Restatement> restatements;   // what its constructors hand its bases
        Place place;
        Comment comment;
        void updateQualifiedName();
        [[nodiscard]] constexpr bool isStructOrUnion() const
            { return kind == TypeKind::Struct || kind == TypeKind::Union; }
        [[nodiscard]] constexpr bool isAliasOrDefined() const
            { return kind == TypeKind::Alias || kind == TypeKind::Defined; }
        [[nodiscard]] bool opensScope() const;
        // The scope it is declared in: its namespace, or the type it is nested in.
        [[nodiscard]] std::wstring_view enclosingScope() const;
        // Whether the type is part of the surface: exported, and not private to a class.
        [[nodiscard]] bool isPublic() const { return exported && access != Access::Private; }
    };

    // A function at namespace scope.
    export struct FreeFunction
    {
        Function function;
        std::wstring nameSpace;
        std::wstring module;
        bool exported{ false };
    };

    // A constant or a variable at namespace scope.
    export struct Variable
    {
        Field field;
        std::wstring nameSpace;
        std::wstring module;
        std::wstring declaration;   // as written up to the semicolon, lines and comments kept
        bool exported{ false };
    };

    export struct Import
    {
        std::wstring name;
        bool exported{ false };
    };

    // A module unit: an interface or an implementation, with what it imports. A read of any C++
    // takes a header for one, named by its path under the tree, its includes for its imports.
    export struct Module
    {
        std::wstring name;
        std::size_t file{ 0 };
        bool isInterface{ false };
        bool isHeader{ false };
        SourceLanguage language{ SourceLanguage::Cpp };
        std::vector<Import> imports;
    };

    export struct SourceFile
    {
        std::filesystem::path path;
        std::wstring relative;   // to its root, with forward slashes
        std::wstring module;
        std::size_t root{ 0 };   // the folder of the sources it was read from, by its index
    };

    // A folder of sources a surface is read from, and whether the folders under it are read too.
    export struct SourceFolder
    {
        std::filesystem::path path;
        bool subfolders{ true };
    };

    // A bind written in a constructor - INIT_PROPERTY, BIND_MEMBER and its kind - by the name it
    // names, for the checks.
    export struct Binding
    {
        std::wstring name;
        Place place;
    };

    // A using-declaration at a header's namespace scope, naming a declaration into its namespace.
    export struct Republication
    {
        std::size_t file{ 0 };
        std::wstring nameSpace;   // where the using-declaration stands
        std::wstring named;       // as spelled after using
    };

    // An include standing in a header, and the namespace around it, which the header it names
    // declares into.
    export struct EnclosedInclude
    {
        std::size_t file{ 0 };    // where the include stands
        std::wstring included;    // as spelled between the brackets or the quotes
        std::wstring nameSpace;
    };

    // A declaration the scanner could not read as the routine asks, reported with the checks.
    export struct Problem
    {
        bool error{ true };
        Place place;
        std::wstring text;
    };

    export using Properties = std::vector<Property>;
    export using Restatements = std::vector<Restatement>;
    export using Events = std::vector<Event>;
    export using Functions = std::vector<Function>;
    export using Usings = std::vector<Using>;
    export using Fields = std::vector<Field>;
    export using EnumMembers = std::vector<EnumMember>;
    export using Types = std::vector<Type>;
    export using FreeFunctions = std::vector<FreeFunction>;
    export using Variables = std::vector<Variable>;
    export using Modules = std::vector<Module>;
    export using SourceFiles = std::vector<SourceFile>;
    export using SourceFolders = std::vector<SourceFolder>;
    // The folders a surface's files are named from, in the order its roots count them.
    export using SourceRoots = std::vector<std::filesystem::path>;
    // The folder a file of the surface stands in, as a path under the root.
    export [[nodiscard]] std::wstring folderOf(std::wstring_view relativeFile);
    export [[nodiscard]] std::optional<std::filesystem::path> sourcePath(const SourceRoots&, const SourceFile&);
    export using Bindings = std::vector<Binding>;
    export using Republications = std::vector<Republication>;
    export using EnclosedIncludes = std::vector<EnclosedInclude>;
    export using Places = std::vector<Place>;
    export using Problems = std::vector<Problem>;
    export using Names = std::vector<std::wstring>;
    // When a tree was read, to the second; nothing for a surface no scan stamped.
    export using ScanStamp = std::optional<std::chrono::sys_seconds>;

    // What reading one file puts into a surface, list by list.
    export struct FileRecords
    {
        Modules modules;
        Types types;
        FreeFunctions functions;
        Variables variables;
        Bindings bindings;
        Places propsReads;
        Problems problems;
        Republications republications;
        EnclosedIncludes enclosedIncludes;
    };

    // How many records each list of a surface holds - where the next file's own begin.
    export struct RecordCounts
    {
        std::size_t modules{ 0 };
        std::size_t types{ 0 };
        std::size_t functions{ 0 };
        std::size_t variables{ 0 };
        std::size_t bindings{ 0 };
        std::size_t propsReads{ 0 };
        std::size_t problems{ 0 };
        std::size_t republications{ 0 };
        std::size_t enclosedIncludes{ 0 };
    };

    // A mixin's arguments keep the scopes and units that supplied them, even inside another base.
    export struct BaseReading
    {
        std::wstring spelling;
        std::wstring_view scope;
        std::wstring_view module;
        std::vector<BaseReading> arguments{};
        [[nodiscard]] bool hasArgumentList() const;
        bool operator==(const BaseReading&) const = default;
    };

    export struct ResolvedBase
    {
        const Type* type{};
        BaseReading reading;
        std::wstring publicSpelling;
    };

    // The tree as the scanner read it. Types are looked up by qualified name.
    export class Surface
    {
    public:
        [[nodiscard]] const SourceFiles& files() const { return m_files; }
        [[nodiscard]] const Modules& modules() const { return m_modules; }
        [[nodiscard]] const Types& types() const { return m_types; }
        [[nodiscard]] Types& types() { return m_types; }
        [[nodiscard]] const FreeFunctions& functions() const { return m_functions; }
        [[nodiscard]] FreeFunctions& functions() { return m_functions; }
        [[nodiscard]] const Variables& variables() const { return m_variables; }
        [[nodiscard]] const Bindings& bindings() const { return m_bindings; }
        // Where Props::get is written by hand rather than through READ_PROPERTY.
        [[nodiscard]] const Places& propsReads() const { return m_propsReads; }
        [[nodiscard]] const Problems& problems() const { return m_problems; }
        // When the scan that read the tree ran - carried through edits, which read nothing.
        [[nodiscard]] const ScanStamp& scanned() const { return m_scanned; }
        void setScanned(const ScanStamp& value) { m_scanned = value; }
        [[nodiscard]] ScanMode mode() const { return m_mode; }   // how the tree was read
        void setMode(const ScanMode value) { m_mode = value; }
        // How its comments gave the hints.
        [[nodiscard]] HintRules hintRules() const { return m_hintRules; }
        void setHintRules(const HintRules value) { m_hintRules = value; }

        [[nodiscard]] std::wstring folderAt(const Place&) const;
        std::size_t addFile(SourceFile);
        void addModule(Module);
        void addType(Type);
        void addFunction(FreeFunction);
        void addVariable(Variable);
        void addBinding(Binding);
        void addPropsRead(Place);
        void addProblem(Problem);
        void addRepublication(Republication);
        void addEnclosedInclude(EnclosedInclude);
        // Takes the other's records over as they stand; their file indexes are this surface's.
        void append(Surface&&);
        [[nodiscard]] RecordCounts recordCounts() const;
        // A copy of what the surface took in since it held the counts.
        [[nodiscard]] FileRecords recordsSince(const RecordCounts&) const;
        // Takes in one file's records as reading the file puts them, every place naming the file.
        void addRecords(const FileRecords&, std::size_t file);
        // Drops what the surface took in since it held the counts.
        void dropRecordsSince(const RecordCounts&);

        [[nodiscard]] const Type* typeNamed(std::wstring_view qualifiedName) const;
        [[nodiscard]] Type* typeNamed(std::wstring_view qualifiedName);
        // The type a name spelled in a scope stands for, aliases followed. See README#names
        [[nodiscard]] const Type* resolve(std::wstring_view spelled,
            std::wstring_view scope) const;
        // The type a name spelled in a scope names, an alias as itself.
        [[nodiscard]] const Type* named(std::wstring_view spelled,
            std::wstring_view scope) const;
        // The public type a name spelled in a scope names, a private alias followed.
        [[nodiscard]] const Type* publicType(std::wstring_view spelled,
            std::wstring_view scope) const;
        // The language the module is written in; C++ for a module the surface does not hold.
        [[nodiscard]] SourceLanguage languageOf(std::wstring_view module) const;
        [[nodiscard]] ResolvedBase resolveBase(BaseReading) const;
        // Tests the type and its bases nearest first. An unresolved base has a null type.
        [[nodiscard]] bool anyInHierarchy(const Type&,
            const std::function<bool(const Type*, const BaseReading&)>& matches,
            std::size_t depth = 0) const;
        // Whether the base chain reaches Control or TControl, template arguments walked as bases.
        [[nodiscard]] bool reachesControl(const Type&) const;
        // What a designer shows a property of the type as.
        [[nodiscard]] std::wstring valueKindOf(std::wstring_view type, std::wstring_view scope,
            bool& optional) const;
        // A type's properties with one entry per place a value lands: several bindings on one
        // target are one property accepting several spellings.
        [[nodiscard]] Properties mergedProperties(const Type&) const;
        // Fills in what the scan leaves to the whole: control marks, value kinds, and the types
        // of the restatements, those naming none dropped.
        void resolveAll();
        // Puts what a header declares into the namespace it is included from inside. See README
        void encloseIncludes();
        // Moves what headers re-publish into the namespace that re-publishes it. See README
        void republish();
        // Keeps one entry of a free function declared again with the same parameters: the
        // commented one, and between two alike, the declaration a definition follows.
        void dropRedeclarations();
        // Members belong to their type's folder, even when declared in another file.
        void forEachComment(const std::function<void(const Comment&)>&,
            std::optional<std::wstring_view> folder = std::nullopt) const;
        // The comment the surface holds at that address, to be written; null where it holds none.
        [[nodiscard]] Comment* writableComment(const Comment&);
        // Moves every place in the file from the line on by the count, lines having been put in
        // or taken out there.
        void shiftLines(std::size_t file, std::size_t fromLine, std::ptrdiff_t count);
    private:
        enum class AliasStop
        {
            NonAlias,
            PublicType
        };
    private:
        [[nodiscard]] ResolvedBase followAliases(BaseReading, AliasStop,
            std::size_t lookupDepth = 0) const;
        [[nodiscard]] const Type* lookUp(std::wstring_view spelled, std::wstring_view scope,
            std::size_t depth = 0) const;
        // A missing argument count requests only an exact spelling.
        [[nodiscard]] const Type* typeUnder(std::wstring_view qualified,
            std::optional<std::size_t> arguments) const;
        // Whether a type takes the arguments a spelling hands it: a Delphi type takes the count
        // its own name declares - TList none, TList<T> one - and a C++ template takes any.
        [[nodiscard]] bool matchesArguments(const Type&, std::size_t arguments) const;
        void indexType(std::size_t index);
        // The type of that name nested in one of the type's bases, the nearest base first.
        [[nodiscard]] const Type* inheritedType(const Type& owner, std::wstring_view name,
            std::size_t depth) const;
        // Whether the restatement's spelling names a type the surface holds, which is then its
        // type: a construction's, an enum's member's, a constant's declared one.
        [[nodiscard]] bool settleRestatement(Restatement&, std::wstring_view scope) const;
        // Answers the namespace the declaration a re-publication names stands in, and moves the
        // declaration into the re-publication's own; nothing where the surface holds none.
        std::optional<std::wstring> moveRepublished(const Republication&);
        void rekeyType(std::size_t index, std::wstring nameSpace);
        // The file an include names; nothing where the tree holds none, or several it may be.
        [[nodiscard]] std::optional<std::size_t> fileIncluded(const EnclosedInclude&) const;
    private:
        SourceFiles m_files;
        Modules m_modules;
        Types m_types;
        FreeFunctions m_functions;
        Variables m_variables;
        Bindings m_bindings;
        Places m_propsReads;
        Problems m_problems;
        Republications m_republications;
        EnclosedIncludes m_enclosedIncludes;
        ScanStamp m_scanned{};
        ScanMode m_mode{ ScanMode::AnyCppAndDelphi };
        HintRules m_hintRules{};
        // The types of one qualified name, argument lists taken off - Unit::TList holds TList
        // and TList<T> both. See README#names
        std::unordered_map<std::wstring, std::vector<std::size_t>> m_byQualifiedHead;
        std::unordered_map<std::wstring, std::vector<std::size_t>> m_byBareName;
        std::unordered_map<std::wstring, SourceLanguage> m_languageByModule;
    };

    // Whether a using-declaration names the base's constructors - using Base::Base.
    export [[nodiscard]] bool inheritsConstructors(const Using&);
    export [[nodiscard]] bool isNested(const Type&);
    // The last component of a qualified name.
    export [[nodiscard]] std::wstring_view bareName(std::wstring_view qualified);
    // A spelled type with every argument list taken off - Outer::Inner of Outer<int>::Inner.
    export [[nodiscard]] std::wstring withoutArguments(std::wstring_view spelled);
    // The template arguments of a spelled type, split at the top level.
    export [[nodiscard]] Names argumentsOf(std::wstring_view spelled);
    // A type spelling with const, references and pointers taken off.
    export [[nodiscard]] std::wstring_view plainType(std::wstring_view spelled);
    // The names a template head declares - T of typename T, N of std::size_t N.
    export [[nodiscard]] Names templateParameterNames(std::wstring_view parameters);
    // The names a type's parameters go by: a Delphi generic's stand in its own name, TList<T>,
    // and a C++ template's in its template head.
    export [[nodiscard]] Names parameterNames(const Type&);

    export constexpr std::size_t k_maxBaseDepth = 16;   // how far to follow a chain of template bases
    export [[nodiscard]] std::optional<BaseReading> readBase(const Type&, const BaseReading&,
        std::wstring_view base, std::wstring_view scope);
    // Whether a base spelled inside a type is one of the type's own template parameters.
    export [[nodiscard]] bool isTemplateParameter(const Type&, std::wstring_view spelled);

    export struct CppNesting
    {
        std::size_t brackets{};
        std::size_t angles{};
        bool inDefault{};

        [[nodiscard]] bool outside() const { return brackets == 0 && angles == 0; }
        void take(std::wstring_view line, std::size_t index);
    };
    // The text cut at its top-level commas, each piece trimmed - a macro's or template's arguments.
    export [[nodiscard]] Names splitArguments(std::wstring_view text);
    export [[nodiscard]] std::wstring_view withoutDefault(std::wstring_view parameter);
    // The text with its blanks trimmed off both ends.
    export [[nodiscard]] std::wstring_view trimmed(std::wstring_view text);
    export [[nodiscard]] bool isBlank(std::wstring_view line);
    // A markdown heading's anchor, the way a renderer makes one, of the name's last component.
    export [[nodiscard]] std::wstring slug(std::wstring_view text);
    // The reference a comment's words end with, cut off them: the word See, the note's stem, an
    // optional # and anchor, and nothing after. The anchor defaults to the name's own slug.
    export [[nodiscard]] std::optional<Reference> cutReference(std::wstring& text,
        std::wstring_view name);
}
