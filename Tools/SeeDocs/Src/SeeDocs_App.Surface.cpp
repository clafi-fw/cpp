module SeeDocs_App.Surface;

import SeeDocs_App.PascalLibraries;

import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App
{
    using namespace ClaFi;

    namespace
    {
        [[nodiscard]] bool isAssignment(const wchar_t before, const wchar_t mark, const wchar_t after)
        {
            return mark == L'=' && after != L'='
                && std::wstring_view{ L"=!<>" }.find(before) == std::wstring_view::npos;
        }
    }

    void CppNesting::take(const std::wstring_view line, const std::size_t index)
    {
        const wchar_t mark = line[index];
        if (mark == L'(' || mark == L'[' || mark == L'{')
        {
            ++brackets;
            return;
        }
        if (brackets)
        {
            if (mark == L')' || mark == L']' || mark == L'}')
            {
                --brackets;
            }
            return;
        }

        const wchar_t before = index ? line[index - 1] : L' ';
        const wchar_t after = index + 1 < line.size() ? line[index + 1] : L' ';
        if (mark == L'<' && before != L'<' && after != L'<' && after != L'=')
        {
            const std::wstring_view left = rightTrimmedView(line.substr(0, index), L" \t");
            if (!left.empty() && asciiDigit(left.back()))
            {
                const std::size_t start = Syntax::startOfName(left, left.size(), Syntax::Languages::Cpp);
                if (asciiDigit(left[start]))
                {
                    return;
                }
            }
            if (!inDefault || !isHorizontalBlank(before) || !isHorizontalBlank(after))
            {
                ++angles;
            }
        }
        else if (mark == L'>' && angles && before != L'-'
            && (after != L'=' || line.substr(index + 1).starts_with(L"==")))
        {
            --angles;
        }
        else if (!angles && mark == L',')
        {
            inDefault = false;
        }
        else if ((!angles || inDefault) && isAssignment(before, mark, after))
        {
            // Another default ends any pending comparison in the preceding parameter.
            angles = 0;
            inDefault = true;
        }
    }

    std::wstring folderOf(const std::wstring_view relativeFile)
    {
        const std::wstring_view path = relativeFile;
        const std::size_t slash = path.rfind(L'/');
        if (slash == std::wstring_view::npos)
            return {};
        return std::wstring{ path.substr(0, slash) };
    }

    std::optional<std::filesystem::path> sourcePath(const SourceRoots& roots, const SourceFile& file)
    {
        if (file.root >= roots.size())
            return std::nullopt;
        return (roots[file.root] / file.path).lexically_normal();
    }

    namespace
    {
        constexpr std::wstring_view k_scope = L"::";

        // What a designer can type into a box, by the type's spelling.
        struct KnownKind
        {
            std::wstring_view type;
            std::wstring_view kind;
        };

        constexpr auto k_knownKinds = std::to_array<KnownKind>({
            { L"bool", L"bool" },
            { L"int", L"int" },
            { L"float", L"float" },
            { L"double", L"float" },
            { L"std::size_t", L"int" },
            { L"std::uint32_t", L"int" },
            { L"std::int32_t", L"int" },
            { L"std::uintptr_t", L"int" },
            { L"std::uint8_t", L"int" },
            { L"std::uint64_t", L"int" },
            { L"std::wstring", L"text" },
            { L"std::wstring_view", L"text" },
            { L"std::string", L"text" },
            { L"std::vector", L"object" },
            { L"wchar_t", L"text" },
            { L"char", L"text" },
            { L"CustomFloatPoint", L"float2" },
            { L"FloatPoint", L"float2" },
            { L"IntPoint", L"int2" },
            { L"FloatRect", L"float4" },
            { L"IntRect", L"int4" },
            { L"Color", L"color" },
            { L"Rgb", L"color" },
            // A callback is wired, not typed: a designer offers it the way it offers an event.
            { L"std::function", L"handler" }
        });

        constexpr std::wstring_view k_unknownKind = L"unknown";
        constexpr std::wstring_view k_objectKind = L"object";
        constexpr std::wstring_view k_enumKind = L"enum";
        constexpr std::wstring_view k_numberKind = L"number";
        constexpr std::wstring_view k_optionalType = L"std::optional";
        constexpr std::wstring_view k_numericWrapper = L"NumericValueWrapper";
        constexpr std::wstring_view k_control = L"Control";
        constexpr std::wstring_view k_richControl = L"RichControl";
        // How many aliases a spelling is followed through before it is given up as circular.
        constexpr std::size_t k_aliasDepth = 8;
        // How deep a look-up runs inside the base walks of others before it gives up.
        constexpr std::size_t k_lookUpDepth = 8;

        [[nodiscard]] std::optional<std::wstring_view> knownKind(const std::wstring_view type)
        {
            for (const KnownKind& known : k_knownKinds)
            {
                if (known.type == type)
                    return known.kind;
            }
            return std::nullopt;
        }

        // The known kind of a spelling, tried whole and then by its last component.
        [[nodiscard]] std::optional<std::wstring_view> knownKindOf(const std::wstring_view type)
        {
            if (const std::optional<std::wstring_view> whole = knownKind(type))
                return whole;
            return knownKind(bareName(type));
        }

        // A matched template list replaces all the marks inside it. An unmatched less-than
        // in a default expression leaves the following commas at the enclosing level.
        [[nodiscard]] std::vector<TextRange> argumentMarks(const std::wstring_view text)
        {
            std::vector<TextRange> marks;
            std::vector<std::size_t> angles;
            CppNesting nesting;
            Syntax::visitTokens(Syntax::Languages::Cpp, text, [&](const Syntax::Token& token) {
                if (token.kind != Syntax::TokenKind::Punctuation
                    && token.kind != Syntax::TokenKind::Operator)
                    return;
                for (std::size_t i = token.range.start; i < token.range.end(); ++i)
                {
                    const wchar_t current = text[i];
                    const std::size_t previous = nesting.angles;
                    nesting.take(text, i);
                    if (nesting.brackets)
                    {
                        continue;
                    }
                    const wchar_t before = i == 0 ? L' ' : text[i - 1];
                    const wchar_t after = i + 1 == text.size() ? L' ' : text[i + 1];
                    if (isAssignment(before, current, after))
                    {
                        angles.resize(nesting.angles);
                        marks.push_back({ i, 1 });
                    }
                    else if (nesting.angles > previous)
                    {
                        angles.push_back(marks.size());
                        marks.push_back({ i, 1 });
                    }
                    else if (nesting.angles < previous)
                    {
                        marks.resize(angles.back() + 1);
                        angles.pop_back();
                        marks.back().length = i + 1 - marks.back().start;
                    }
                    else if (current == L':' && after == L':')
                    {
                        marks.push_back({ i, 2 });
                        ++i;
                    }
                    else if (current == L',')
                    {
                        marks.push_back({ i, 1 });
                    }
                }
            });
            return marks;
        }

        constexpr std::wstring_view k_see = L"See";

        // What a note's stem and a heading's anchor are spelled with.
        [[nodiscard]] bool isStemChar(const wchar_t value)
        {
            return Syntax::isNameChar(value, Syntax::Languages::Text)
                || value == L'.' || value == L'-' || value == L' ';
        }

        [[nodiscard]] bool isAnchorChar(const wchar_t value)
        {
            return Syntax::isNameChar(value, Syntax::Languages::Text) || value == L'-';
        }

        // The namespace enclosing a namespace - empty for a top-level one and for the global one.
        [[nodiscard]] std::wstring_view enclosing(const std::wstring_view nameSpace)
        {
            const std::size_t cut = nameSpace.rfind(k_scope);
            if (cut == std::wstring_view::npos)
                return {};
            return nameSpace.substr(0, cut);
        }

        // The scope a scope stands in, a template's arguments read past - empty at the top.
        [[nodiscard]] std::wstring_view outerScope(const std::wstring_view scope)
        {
            const std::wstring_view bare = bareName(scope);
            if (bare.size() == scope.size())
                return {};
            return scope.substr(0, scope.size() - bare.size() - k_scope.size());
        }

        // Whether a namespace is that one or stands inside it.
        [[nodiscard]] bool isWithin(const std::wstring_view nameSpace,
            const std::wstring_view outer)
        {
            if (!nameSpace.starts_with(outer))
                return false;
            const std::wstring_view rest = nameSpace.substr(outer.size());
            return rest.empty() || rest.starts_with(k_scope);
        }

        // A parameter list as a declaration and its definition both spell it: defaults off.
        [[nodiscard]] std::wstring withoutDefaults(const std::wstring_view parameters)
        {
            std::wstring result;
            for (const std::wstring& parameter : splitArguments(parameters))
            {
                if (!result.empty())
                    result += L", ";
                result += withoutDefault(parameter);
            }
            return result;
        }

        // How many leading components two namespaces share.
        [[nodiscard]] std::size_t sharedPrefix(const std::wstring_view left,
            const std::wstring_view right)
        {
            std::size_t shared = 0;
            std::size_t i = 0;
            while (i < left.size() && i < right.size() && left[i] == right[i])
            {
                if (left.substr(i).starts_with(k_scope))
                    ++shared;
                ++i;
            }
            if (i == left.size() && i == right.size())
                ++shared;
            return shared;
        }

        // The library a Delphi unit's class names are read in, by the units it uses.
        [[nodiscard]] ClassLibrary libraryOf(const Modules& modules, const std::wstring_view module)
        {
            for (const Module& candidate : modules)
            {
                if (candidate.name != module)
                    continue;
                const bool fireMonkey = std::ranges::any_of(candidate.imports,
                    [](const Import& imported){
                        return isFireMonkeyUnit(imported.name);
                    });
                return fireMonkey ? ClassLibrary::FireMonkey : ClassLibrary::Vcl;
            }
            return ClassLibrary::Vcl;
        }

        // Every declaration's place and comment, a type's own ahead of its members', until the
        // visitor answers true. The containers are the surface's, const or not alike.
        template<typename Types, typename Functions, typename Variables, typename Visit>
        void visitDeclarations(Types& types, Functions& functions, Variables& variables,
            const Visit& visit)
        {
            const auto visitAll = [&](auto& records) {
                for (auto& record : records)
                {
                    if (visit(record.place, record.comment))
                        return true;
                }
                return false;
            };
            for (auto& type : types)
            {
                const bool stopped = visit(type.place, type.comment)
                    || visitAll(type.properties)
                    || visitAll(type.events)
                    || visitAll(type.functions)
                    || visitAll(type.usings)
                    || visitAll(type.fields)
                    || visitAll(type.members);
                if (stopped)
                    return;
            }
            for (auto& free : functions)
            {
                if (visit(free.function.place, free.function.comment))
                    return;
            }
            for (auto& variable : variables)
            {
                if (visit(variable.field.place, variable.field.comment))
                    return;
            }
        }

        // The list's records from the index on.
        template<typename List>
        [[nodiscard]] List tailOf(const List& list, const std::size_t from)
        {
            return List{ list.begin() + static_cast<std::ptrdiff_t>(from), list.end() };
        }

        template<typename List>
        void cutTo(List& list, const std::size_t size)
        {
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(size), list.end());
        }
    }

    StepClock::StepClock(ScanSteps* steps)
        :
        m_steps{ steps },
        m_last{ std::chrono::steady_clock::now() }
    {
    }

    void StepClock::lap(const std::wstring_view step)
    {
        if (!m_steps)
            return;
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        const std::chrono::steady_clock::duration duration = now - m_last;
        m_last = now;
        for (ScanStep& known : *m_steps)
        {
            if (known.name == step)
            {
                known.duration += duration;
                return;
            }
        }
        m_steps->push_back({ .name = std::wstring{ step }, .duration = duration });
    }

    void Type::updateQualifiedName()
    {
        qualifiedName = nameSpace.empty() ? name : nameSpace + std::wstring{ k_scope } + name;
    }

    bool Type::opensScope() const
    {
        return kind == TypeKind::Class || isStructOrUnion()
            || kind == TypeKind::Enum || kind == TypeKind::Interface;
    }

    std::wstring_view Type::enclosingScope() const
    {
        return outerScope(qualifiedName);
    }

    std::wstring Surface::folderAt(const Place& place) const
    {
        return folderOf(m_files[place.file].relative);
    }

    std::size_t Surface::addFile(SourceFile file)
    {
        m_files.push_back(std::move(file));
        return m_files.size() - 1;
    }

    void Surface::addModule(Module module)
    {
        if (module.language != SourceLanguage::Cpp)
            m_languageByModule[module.name] = module.language;
        m_modules.push_back(std::move(module));
    }

    void Surface::addType(Type type)
    {
        m_types.push_back(std::move(type));
        indexType(m_types.size() - 1);
    }

    void Surface::addFunction(FreeFunction function)
    {
        m_functions.push_back(std::move(function));
    }

    void Surface::addVariable(Variable variable)
    {
        m_variables.push_back(std::move(variable));
    }

    void Surface::addBinding(Binding binding)
    {
        m_bindings.push_back(std::move(binding));
    }

    void Surface::addPropsRead(const Place place)
    {
        m_propsReads.push_back(place);
    }

    void Surface::addProblem(Problem problem)
    {
        m_problems.push_back(std::move(problem));
    }

    void Surface::addRepublication(Republication republication)
    {
        m_republications.push_back(std::move(republication));
    }

    void Surface::addEnclosedInclude(EnclosedInclude include)
    {
        m_enclosedIncludes.push_back(std::move(include));
    }

    void Surface::append(Surface&& other)
    {
        for (Module& module : other.m_modules)
            addModule(std::move(module));
        for (Type& type : other.m_types)
            addType(std::move(type));
        for (FreeFunction& function : other.m_functions)
            addFunction(std::move(function));
        for (Variable& variable : other.m_variables)
            addVariable(std::move(variable));
        for (Binding& binding : other.m_bindings)
            addBinding(std::move(binding));
        for (const Place place : other.m_propsReads)
            addPropsRead(place);
        for (Problem& problem : other.m_problems)
            addProblem(std::move(problem));
        for (Republication& republication : other.m_republications)
            addRepublication(std::move(republication));
        for (EnclosedInclude& include : other.m_enclosedIncludes)
            addEnclosedInclude(std::move(include));
    }

    RecordCounts Surface::recordCounts() const
    {
        return {
            .modules = m_modules.size(),
            .types = m_types.size(),
            .functions = m_functions.size(),
            .variables = m_variables.size(),
            .bindings = m_bindings.size(),
            .propsReads = m_propsReads.size(),
            .problems = m_problems.size(),
            .republications = m_republications.size(),
            .enclosedIncludes = m_enclosedIncludes.size()
        };
    }

    FileRecords Surface::recordsSince(const RecordCounts& counts) const
    {
        return {
            .modules = tailOf(m_modules, counts.modules),
            .types = tailOf(m_types, counts.types),
            .functions = tailOf(m_functions, counts.functions),
            .variables = tailOf(m_variables, counts.variables),
            .bindings = tailOf(m_bindings, counts.bindings),
            .propsReads = tailOf(m_propsReads, counts.propsReads),
            .problems = tailOf(m_problems, counts.problems),
            .republications = tailOf(m_republications, counts.republications),
            .enclosedIncludes = tailOf(m_enclosedIncludes, counts.enclosedIncludes)
        };
    }

    void Surface::addRecords(const FileRecords& records, const std::size_t file)
    {
        FileRecords placed = records;
        const auto renumber = [file](Place& place, Comment&) {
            place.file = file;
            return false;
        };
        visitDeclarations(placed.types, placed.functions, placed.variables, renumber);
        for (Module& module : placed.modules)
        {
            module.file = file;
            addModule(std::move(module));
        }
        for (Type& type : placed.types)
        {
            for (Restatement& restatement : type.restatements)
                restatement.place.file = file;
            addType(std::move(type));
        }
        for (FreeFunction& function : placed.functions)
            addFunction(std::move(function));
        for (Variable& variable : placed.variables)
            addVariable(std::move(variable));
        for (Binding& binding : placed.bindings)
        {
            binding.place.file = file;
            addBinding(std::move(binding));
        }
        for (Place& place : placed.propsReads)
        {
            place.file = file;
            addPropsRead(place);
        }
        for (Problem& problem : placed.problems)
        {
            problem.place.file = file;
            addProblem(std::move(problem));
        }
        for (Republication& republication : placed.republications)
        {
            republication.file = file;
            addRepublication(std::move(republication));
        }
        for (EnclosedInclude& include : placed.enclosedIncludes)
        {
            include.file = file;
            addEnclosedInclude(std::move(include));
        }
    }

    // The look-ups are built again: a type dropped may have hidden an earlier one of its name.
    void Surface::dropRecordsSince(const RecordCounts& counts)
    {
        cutTo(m_modules, counts.modules);
        cutTo(m_types, counts.types);
        cutTo(m_functions, counts.functions);
        cutTo(m_variables, counts.variables);
        cutTo(m_bindings, counts.bindings);
        cutTo(m_propsReads, counts.propsReads);
        cutTo(m_problems, counts.problems);
        cutTo(m_republications, counts.republications);
        cutTo(m_enclosedIncludes, counts.enclosedIncludes);
        m_byQualifiedHead.clear();
        m_byBareName.clear();
        m_languageByModule.clear();
        for (std::size_t index = 0; index != m_types.size(); ++index)
            indexType(index);
        for (const Module& module : m_modules)
        {
            if (module.language != SourceLanguage::Cpp)
                m_languageByModule[module.name] = module.language;
        }
    }

    const Type* Surface::typeNamed(const std::wstring_view qualifiedName) const
    {
        return typeUnder(qualifiedName, std::nullopt);
    }

    Type* Surface::typeNamed(const std::wstring_view qualifiedName)
    {
        return const_cast<Type*>(std::as_const(*this).typeNamed(qualifiedName));
    }

    const Type* Surface::resolve(const std::wstring_view spelled,
        const std::wstring_view scope) const
    {
        return resolveBase({ std::wstring{ spelled }, scope, {} }).type;
    }

    const Type* Surface::named(const std::wstring_view spelled,
        const std::wstring_view scope) const
    {
        return lookUp(plainType(spelled), scope);
    }

    const Type* Surface::publicType(const std::wstring_view spelled,
        const std::wstring_view scope) const
    {
        const Type* type = followAliases({ std::wstring{ spelled }, scope, {} },
            AliasStop::PublicType).type;
        return type && type->isPublic() ? type : nullptr;
    }

    SourceLanguage Surface::languageOf(const std::wstring_view module) const
    {
        const auto found = m_languageByModule.find(std::wstring{ module });
        return found == m_languageByModule.end() ? SourceLanguage::Cpp : found->second;
    }

    ResolvedBase Surface::resolveBase(BaseReading reading) const
    {
        return followAliases(std::move(reading), AliasStop::NonAlias);
    }

    bool Surface::anyInHierarchy(const Type& owner,
        const std::function<bool(const Type*, const BaseReading&)>& matches,
        const std::size_t depth) const
    {
        struct Visit
        {
            const Type* type{};
            BaseReading reading;
            std::size_t distance{};
        };

        // Keep earlier visits for cycle detection. A mixin can occur with different arguments,
        // including names spelled alike in different scopes.
        std::deque<Visit> visits;
        visits.push_back({ &owner, { owner.name, owner.enclosingScope(), owner.module } });
        for (std::size_t i = 0; i != visits.size(); ++i)
        {
            const Visit& here = visits[i];
            if (matches(here.type, here.reading))
                return true;
            if (!here.type || (here.distance >= k_maxBaseDepth && here.reading.hasArgumentList()))
                continue;
            for (const std::wstring& base : here.type->bases)
            {
                std::optional<BaseReading> reading = readBase(*here.type, here.reading, base,
                    here.type->enclosingScope());
                if (!reading)
                    continue;
                ResolvedBase target =
                    followAliases(std::move(*reading), AliasStop::NonAlias, depth);
                const bool seen = std::ranges::any_of(visits, [&](const Visit& visit) {
                    return visit.type == target.type && visit.reading == target.reading;
                });
                if (!seen)
                    visits.push_back({ target.type, std::move(target.reading), here.distance + 1 });
            }
        }
        return false;
    }

    bool Surface::reachesControl(const Type& type) const
    {
        if (type.kind != TypeKind::Class)
            return false;
        const bool pascal = languageOf(type.module) == SourceLanguage::Pascal;
        return anyInHierarchy(type, [&](const Type* found, const BaseReading& reading) {
            if (!found)
            {
                if (!pascal)
                    return false;
                const std::wstring head = withoutArguments(plainType(reading.spelling));
                return isLibraryControl(bareName(head), libraryOf(m_modules, reading.module));
            }
            const std::wstring_view bare = bareName(found->name);
            return pascal ? isControlRoot(bare) : bare == k_control || bare == k_richControl;
        });
    }

    std::wstring Surface::valueKindOf(const std::wstring_view type, const std::wstring_view scope,
        bool& optional) const
    {
        optional = false;
        BaseReading reading{ std::wstring{ plainType(type) }, scope, {} };
        // A pointer to member is the kind of what it points at: the class it reaches into says
        // where the value lives, not what the value is.
        if (reading.spelling.find(L"::*") != std::wstring::npos)
            reading.spelling = reading.spelling.substr(0, reading.spelling.find(L' '));

        for (std::size_t depth = 0; depth != k_aliasDepth; ++depth)
        {
            // An optional reached through an alias is seen through the same way.
            if (withoutArguments(plainType(reading.spelling)) == k_optionalType)
            {
                if (reading.arguments.empty())
                {
                    const Names arguments = argumentsOf(reading.spelling);
                    if (arguments.empty())
                        return std::wstring{ k_unknownKind };
                    reading.spelling = arguments.front();
                }
                else
                {
                    BaseReading value = std::move(reading.arguments.front());
                    reading = std::move(value);
                }
                optional = true;
            }
            const std::wstring_view spelled = plainType(reading.spelling);
            const std::wstring head = withoutArguments(spelled);
            if (const std::optional<std::wstring_view> known = knownKindOf(head))
                return std::wstring{ *known };

            const Type* found = lookUp(spelled, reading.scope);
            if (!found)
                return std::wstring{ k_unknownKind };
            if (found->kind == TypeKind::Alias)
            {
                std::optional<BaseReading> target = readBase(*found, reading, found->target,
                    found->enclosingScope());
                if (!target)
                    return std::wstring{ k_unknownKind };
                reading = std::move(*target);
                continue;
            }
            if (found->kind == TypeKind::Defined)
                return std::wstring{ k_unknownKind };
            if (found->kind == TypeKind::Enum)
                return std::wstring{ k_enumKind };

            for (const std::wstring& base : found->bases)
            {
                const std::optional<BaseReading> parent =
                    readBase(*found, reading, base, found->enclosingScope());
                if (!parent)
                    continue;
                const std::wstring baseHead = withoutArguments(parent->spelling);
                if (const std::optional<std::wstring_view> known = knownKindOf(baseHead))
                    return std::wstring{ *known };
                if (bareName(baseHead) == k_numericWrapper)
                {
                    const Names arguments = argumentsOf(parent->spelling);
                    if (!arguments.empty())
                    {
                        const std::optional<std::wstring_view> inner =
                            knownKindOf(arguments.front());
                        if (inner)
                            return std::wstring{ *inner };
                    }
                    return std::wstring{ k_numberKind };
                }
            }
            if (found->kind == TypeKind::Struct)
            {
                const Field* only = nullptr;
                std::size_t count = 0;
                for (const Field& field : found->fields)
                {
                    if (field.isStatic || field.access != Access::Public)
                        continue;
                    only = &field;
                    ++count;
                }
                if (count == 1)
                {
                    const std::optional<std::wstring_view> known =
                        knownKindOf(plainType(only->type));
                    if (known)
                        return std::wstring{ *known };
                }
            }
            // A type the tree declares and nothing reduces to a primitive: a designer shows it
            // as an object of its own, not as a value typed into a box.
            return std::wstring{ k_objectKind };
        }
        return std::wstring{ k_unknownKind };
    }

    Properties Surface::mergedProperties(const Type& type) const
    {
        Properties merged;
        std::unordered_map<std::wstring, std::size_t> byTarget;
        for (const Property& property : type.properties)
        {
            const std::wstring key = property.target.empty() ? property.name : property.target;
            const auto found = byTarget.find(key);
            if (!declaresStorage(property.form) && found != byTarget.end())
            {
                // A second read of the same type is the same property read again, not a
                // further spelling it accepts.
                Property& first = merged[found->second];
                const bool known = first.type == property.type
                    || std::find(first.accepts.begin(), first.accepts.end(), property.type)
                        != first.accepts.end();
                if (!known)
                    first.accepts.push_back(property.type);
                continue;
            }
            byTarget[key] = merged.size();
            merged.push_back(property);
        }
        return merged;
    }

    void Surface::resolveAll()
    {
        for (Type& type : m_types)
        {
            type.isControl = reachesControl(type);
            for (Property& property : type.properties)
            {
                property.valueKind =
                    valueKindOf(property.type, type.qualifiedName, property.optional);
            }
            std::erase_if(type.restatements, [&](Restatement& restatement) {
                return !settleRestatement(restatement, type.qualifiedName);
            });
        }
    }

    // **An include puts the header's text where it stands**, so a header written to be included
    // from inside a namespace declares into that one, and its own namespaces stand inside it - as
    // do the headers it includes in turn. The first include reaching a header decides.
    void Surface::encloseIncludes()
    {
        std::set<std::size_t> enclosed;
        std::deque<EnclosedInclude> pending;
        for (const EnclosedInclude& include : m_enclosedIncludes)
        {
            if (!include.nameSpace.empty())
                pending.push_back(include);
        }
        while (!pending.empty())
        {
            const EnclosedInclude include = std::move(pending.front());
            pending.pop_front();
            const std::optional<std::size_t> file = fileIncluded(include);
            if (!file || !enclosed.insert(*file).second)
                continue;
            const auto within = [&include](const std::wstring& nameSpace) {
                if (nameSpace.empty())
                    return include.nameSpace;
                return include.nameSpace + std::wstring{ k_scope } + nameSpace;
            };
            for (std::size_t i = 0; i != m_types.size(); ++i)
            {
                if (m_types[i].place.file == *file)
                    rekeyType(i, within(m_types[i].nameSpace));
            }
            for (FreeFunction& free : m_functions)
            {
                if (free.function.place.file == *file)
                    free.nameSpace = within(free.nameSpace);
            }
            for (Variable& variable : m_variables)
            {
                if (variable.field.place.file == *file)
                    variable.nameSpace = within(variable.nameSpace);
            }
            for (Republication& republication : m_republications)
            {
                if (republication.file == *file)
                    republication.nameSpace = within(republication.nameSpace);
            }
            for (const EnclosedInclude& inner : m_enclosedIncludes)
            {
                if (inner.file != *file)
                    continue;
                EnclosedInclude enclosedInner = inner;
                enclosedInner.nameSpace = within(inner.nameSpace);
                pending.push_back(std::move(enclosedInner));
            }
        }
    }

    // **The namespace a header re-publishes from is its library's implementation**: what the
    // library means to be used it names again where a reader is to find it, and the rest of that
    // namespace, and of every namespace inside it, is how it is made.
    void Surface::republish()
    {
        std::set<std::wstring> implementation;
        for (const Republication& republication : m_republications)
        {
            if (const std::optional<std::wstring> from = moveRepublished(republication))
                implementation.insert(*from);
        }
        if (implementation.empty())
            return;

        const auto hidden = [&implementation](const std::wstring_view nameSpace) {
            return std::ranges::any_of(implementation, [nameSpace](const std::wstring& outer) {
                return isWithin(nameSpace, outer);
            });
        };
        for (Type& type : m_types)
        {
            if (hidden(type.nameSpace))
                type.exported = false;
        }
        std::erase_if(m_functions, [&hidden](const FreeFunction& free) {
            return hidden(free.nameSpace);
        });
        std::erase_if(m_variables, [&hidden](const Variable& variable) {
            return hidden(variable.nameSpace);
        });
    }

    // A definition following its declaration states the function again: the same namespace,
    // name, template head and parameters, defaults aside.
    void Surface::dropRedeclarations()
    {
        std::unordered_map<std::wstring, std::size_t> keptAt;
        FreeFunctions kept;
        for (FreeFunction& free : m_functions)
        {
            const Function& function = free.function;
            const std::wstring key = free.nameSpace + std::wstring{ k_scope }
                + L'<' + withoutDefaults(function.templateParameters) + L'>' + function.overloadKey;
            const auto found = keptAt.find(key);
            if (found == keptAt.end())
            {
                keptAt.emplace(key, kept.size());
                kept.push_back(std::move(free));
                continue;
            }
            FreeFunction& first = kept[found->second];
            const bool firstCommented = !first.function.comment.text.empty();
            const bool commented = !function.comment.text.empty();
            const bool declares = first.function.hasBody && !function.hasBody;
            if ((commented && !firstCommented) || (commented == firstCommented && declares))
                first = std::move(free);
        }
        m_functions = std::move(kept);
    }

    void Surface::forEachComment(const std::function<void(const Comment&)>& visit,
        const std::optional<std::wstring_view> folder) const
    {
        const auto each = [&](const Place&, const Comment& comment) {
            visit(comment);
            return false;
        };
        if (!folder)
        {
            visitDeclarations(m_types, m_functions, m_variables, each);
            return;
        }

        auto types = m_types | std::views::filter([&](const Type& type) {
            return type.folder == *folder;
        });
        auto functions = m_functions | std::views::filter([&](const FreeFunction& free) {
            return folderAt(free.function.place) == *folder;
        });
        auto variables = m_variables | std::views::filter([&](const Variable& variable) {
            return folderAt(variable.field.place) == *folder;
        });
        visitDeclarations(types, functions, variables, each);
    }

    Comment* Surface::writableComment(const Comment& comment)
    {
        Comment* found = nullptr;
        const auto match = [&](Place&, Comment& candidate) {
            if (&candidate == &comment)
                found = &candidate;
            return found != nullptr;
        };
        visitDeclarations(m_types, m_functions, m_variables, match);
        return found;
    }

    void Surface::shiftLines(const std::size_t file, const std::size_t fromLine,
        const std::ptrdiff_t count)
    {
        const auto shift = [&](std::size_t& line) {
            if (line >= fromLine)
                line = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(line) + count);
        };
        const auto shiftPlace = [&](Place& place) {
            if (place.file == file)
                shift(place.line);
        };
        const auto move = [&](Place& place, Comment& comment) {
            if (place.file == file && comment.aboveLine != 0)
                shift(comment.aboveLine);
            if (place.file == file && comment.readAt != 0)
                shift(comment.readAt);
            shiftPlace(place);
            return false;
        };
        visitDeclarations(m_types, m_functions, m_variables, move);
        for (Type& type : m_types)
        {
            for (Restatement& restatement : type.restatements)
                shiftPlace(restatement.place);
        }
        for (Binding& binding : m_bindings)
            shiftPlace(binding.place);
        for (Place& place : m_propsReads)
            shiftPlace(place);
        for (Problem& problem : m_problems)
            shiftPlace(problem.place);
    }

    ResolvedBase Surface::followAliases(BaseReading reading, const AliasStop stop,
        const std::size_t lookupDepth) const
    {
        std::wstring publicSpelling;
        for (std::size_t step = 0; step != k_aliasDepth; ++step)
        {
            const Type* type = lookUp(plainType(reading.spelling), reading.scope, lookupDepth);
            // Pages show the first public alias. Its arguments can be in a different order
            // from those of the type whose bases we visit.
            const bool alias = type && type->kind == TypeKind::Alias;
            if (publicSpelling.empty() && (!alias || type->isPublic()))
                publicSpelling = reading.spelling;
            if (!alias || (stop == AliasStop::PublicType && type->isPublic()))
            {
                return { type, std::move(reading), std::move(publicSpelling) };
            }
            std::optional<BaseReading> target = readBase(*type, reading, type->target,
                type->enclosingScope());
            if (!target)
                break;
            reading = std::move(*target);
        }
        if (publicSpelling.empty())
            publicSpelling = reading.spelling;
        return { nullptr, std::move(reading), std::move(publicSpelling) };
    }

    // **A name is looked up the way C++ looks it up**, then among the types of that name at a
    // namespace's scope, the one nearest. Of the Delphi types of one name, the one taking the
    // arguments the spelling hands it. See README#names
    const Type* Surface::lookUp(std::wstring_view spelled, std::wstring_view scope,
        const std::size_t depth) const
    {
        if (spelled.starts_with(k_scope))
        {
            spelled.remove_prefix(k_scope.size());
            scope = {};
        }
        const std::wstring head = withoutArguments(spelled);
        if (head.empty())
            return nullptr;
        const std::size_t arguments = argumentsOf(bareName(spelled)).size();
        const std::wstring_view bare = bareName(head);
        const auto found = m_byBareName.find(std::wstring{ bare });
        if (found == m_byBareName.end())
            return nullptr;

        if (bare.size() == head.size())
        {
            const bool nestedNamesake = std::ranges::any_of(found->second,
                [this](const std::size_t index) {
                    return isNested(m_types[index]);
                });
            std::wstring_view prefix = scope;
            while (true)
            {
                const std::wstring qualified = prefix.empty()
                    ? std::wstring{ spelled }
                    : std::wstring{ prefix } + std::wstring{ k_scope } + std::wstring{ spelled };
                if (const Type* type = typeUnder(qualified, arguments))
                    return type;
                const Type* owner = nestedNamesake ? typeNamed(prefix) : nullptr;
                if (owner)
                {
                    if (const Type* inherited = inheritedType(*owner, head, depth))
                        return inherited;
                }
                if (prefix.empty())
                    break;
                prefix = outerScope(prefix);
            }
        }

        const std::wstring tail = std::wstring{ k_scope } + head;
        const Type* nearest = nullptr;
        std::size_t nearestShare = 0;
        for (const std::size_t index : found->second)
        {
            const Type& type = m_types[index];
            if (!matchesArguments(type, arguments))
                continue;
            // Outside the scopes it is seen in, a nested type is named with its outer type.
            if (head.size() < withoutArguments(type.name).size())
                continue;
            const std::wstring typeHead = withoutArguments(type.qualifiedName);
            if (typeHead != head && !typeHead.ends_with(tail))
                continue;
            const std::size_t share = sharedPrefix(type.nameSpace, scope);
            if (!nearest || share > nearestShare)
            {
                nearest = &type;
                nearestShare = share;
            }
        }
        return nearest;
    }

    const Type* Surface::typeUnder(const std::wstring_view qualified,
        const std::optional<std::size_t> arguments) const
    {
        const auto found = m_byQualifiedHead.find(withoutArguments(qualified));
        if (found == m_byQualifiedHead.end())
            return nullptr;
        for (const std::size_t index : found->second)
        {
            if (m_types[index].qualifiedName == qualified)
                return &m_types[index];
        }
        if (!arguments)
            return nullptr;
        for (const std::size_t index : found->second)
        {
            if (matchesArguments(m_types[index], *arguments))
                return &m_types[index];
        }
        return nullptr;
    }

    bool Surface::matchesArguments(const Type& type, const std::size_t arguments) const
    {
        if (languageOf(type.module) != SourceLanguage::Pascal)
            return true;
        return argumentsOf(bareName(type.name)).size() == arguments;
    }

    void Surface::indexType(const std::size_t index)
    {
        const Type& type = m_types[index];
        m_byQualifiedHead[withoutArguments(type.qualifiedName)].push_back(index);
        m_byBareName[std::wstring{ bareName(withoutArguments(type.name)) }].push_back(index);
    }

    // A base that is one of a template's parameters stands for the argument the spelling reaching
    // the template gave it, read where that spelling is - which is how a mixin hands its host on.
    const Type* Surface::inheritedType(const Type& owner, const std::wstring_view name,
        const std::size_t depth) const
    {
        if (depth == k_lookUpDepth)
            return nullptr;

        const Type* nested = nullptr;
        const bool found = anyInHierarchy(owner, [&](const Type* type, const BaseReading&) {
            if (!type || type == &owner)
                return false;
            const std::wstring qualified =
                type->qualifiedName + std::wstring{ k_scope } + std::wstring{ name };
            nested = typeNamed(qualified);
            return nested != nullptr;
        }, depth + 1);
        return found ? nested : nullptr;
    }

    // A construction - Padding{ 4.0f } - is of the type it opens with. A qualified name alone is
    // an enum's member, of the enum, or a class's constant, of the constant's declared type. A
    // bare name alone is a constant: one of the file's own the scanner has typed already, else one
    // the tree exports, of its declared type.
    bool Surface::settleRestatement(Restatement& restatement,
        const std::wstring_view scope) const
    {
        const std::wstring& value = restatement.value;
        if (value.ends_with(L'}') || value.ends_with(L')'))
            return named(restatement.type, scope) != nullptr;
        const std::size_t lastScope = value.rfind(k_scope);
        if (lastScope == std::wstring::npos)
        {
            if (!restatement.type.empty())
                return named(restatement.type, scope) != nullptr;
            for (const Variable& variable : m_variables)
            {
                if (variable.field.name != value)
                    continue;
                restatement.type = std::wstring{ plainType(variable.field.type) };
                return named(restatement.type, variable.nameSpace) != nullptr;
            }
            return false;
        }
        const Type* owner = resolve(restatement.type, scope);
        if (!owner)
            return false;
        if (owner->kind == TypeKind::Enum)
            return true;
        const std::wstring member = value.substr(lastScope + k_scope.size());
        for (const Field& field : owner->fields)
        {
            if (!field.isStatic || field.name != member)
                continue;
            restatement.type = std::wstring{ plainType(field.type) };
            return named(restatement.type, owner->qualifiedName) != nullptr;
        }
        return false;
    }

    // Looked up as C++ looks a using-declaration's name up: in the namespace it stands in, then
    // in each one enclosing it. A type moves with the types nested in it and its specializations,
    // a function with every overload of its name.
    std::optional<std::wstring> Surface::moveRepublished(const Republication& republication)
    {
        std::wstring_view named = republication.named;
        std::wstring_view prefix = republication.nameSpace;
        if (named.starts_with(k_scope))
        {
            named.remove_prefix(k_scope.size());
            prefix = {};
        }
        const std::wstring_view bare = bareName(named);
        if (bare.size() == named.size())
            return std::nullopt;

        const std::wstring nested = std::wstring{ bare } + std::wstring{ k_scope };
        const std::wstring specialized = std::wstring{ bare } + L'<';
        while (true)
        {
            const std::wstring qualified = prefix.empty()
                ? std::wstring{ named }
                : std::wstring{ prefix } + std::wstring{ k_scope } + std::wstring{ named };
            const std::wstring from{ enclosing(qualified) };

            std::vector<std::size_t> types;
            for (std::size_t i = 0; i != m_types.size(); ++i)
            {
                const Type& type = m_types[i];
                const bool reached = type.name == bare || type.name.starts_with(nested)
                    || type.name.starts_with(specialized);
                if (type.nameSpace == from && reached)
                    types.push_back(i);
            }
            const auto functionThere = [&from, bare](const FreeFunction& free) {
                return free.nameSpace == from && free.function.name == bare;
            };
            const auto variableThere = [&from, bare](const Variable& variable) {
                return variable.nameSpace == from && variable.field.name == bare;
            };
            const bool reachesFunction = std::ranges::any_of(m_functions, functionThere);
            const bool reachesVariable = std::ranges::any_of(m_variables, variableThere);

            if (!types.empty() || reachesFunction || reachesVariable)
            {
                if (from == republication.nameSpace)
                    return std::nullopt;
                for (const std::size_t index : types)
                    rekeyType(index, republication.nameSpace);
                for (FreeFunction& free : m_functions)
                {
                    if (functionThere(free))
                        free.nameSpace = republication.nameSpace;
                }
                for (Variable& variable : m_variables)
                {
                    if (variableThere(variable))
                        variable.nameSpace = republication.nameSpace;
                }
                return from;
            }
            if (prefix.empty())
                return std::nullopt;
            prefix = enclosing(prefix);
        }
    }

    void Surface::rekeyType(const std::size_t index, std::wstring nameSpace)
    {
        Type& type = m_types[index];
        std::erase(m_byQualifiedHead[withoutArguments(type.qualifiedName)], index);
        type.nameSpace = std::move(nameSpace);
        type.updateQualifiedName();
        m_byQualifiedHead[withoutArguments(type.qualifiedName)].push_back(index);
    }

    // Beside the file the include stands in, under the root of any folder read, or - the build
    // saying where else headers are looked for - the one file whose path ends with the name.
    std::optional<std::size_t> Surface::fileIncluded(const EnclosedInclude& include) const
    {
        const SourceFile& including = m_files[include.file];
        const std::filesystem::path from =
            std::filesystem::path{ including.relative }.parent_path();
        const std::wstring beside = (from / include.included).lexically_normal().generic_wstring();
        const std::wstring ending = L'/' + include.included;
        std::optional<std::size_t> underRoot;
        std::optional<std::size_t> endingIn;
        std::size_t endings = 0;
        for (std::size_t i = 0; i != m_files.size(); ++i)
        {
            const std::wstring& relative = m_files[i].relative;
            if (relative == beside && m_files[i].root == including.root)
                return i;
            if (relative == include.included && !underRoot)
                underRoot = i;
            if (relative.ends_with(ending))
            {
                endingIn = i;
                ++endings;
            }
        }
        if (underRoot)
            return underRoot;
        if (endings == 1)
            return endingIn;
        return std::nullopt;
    }

    bool inheritsConstructors(const Using& declaration)
    {
        return declaration.name == bareName(withoutArguments(declaration.base));
    }

    bool isNested(const Type& type)
    {
        return bareName(type.name).size() != type.name.size();
    }

    std::wstring_view bareName(const std::wstring_view qualified)
    {
        std::size_t cut = qualified.rfind(k_scope);
        if (cut == std::wstring_view::npos)
            return qualified;
        if (qualified.find(L'<') != std::wstring_view::npos)
        {
            cut = std::wstring_view::npos;
            for (const TextRange mark : argumentMarks(qualified))
            {
                if (qualified[mark.start] == L':')
                    cut = mark.start;
            }
        }
        return cut == std::wstring_view::npos ? qualified : qualified.substr(cut + k_scope.size());
    }

    std::wstring withoutArguments(const std::wstring_view spelled)
    {
        if (spelled.find(L'<') == std::wstring_view::npos)
            return std::wstring{ trimmed(spelled) };
        std::wstring result;
        std::size_t start = 0;
        for (const TextRange mark : argumentMarks(spelled))
        {
            if (spelled[mark.start] != L'<' || mark.length == 1)
                continue;
            result += spelled.substr(start, mark.start - start);
            start = mark.end();
        }
        result += spelled.substr(start);
        return std::wstring{ trimmed(result) };
    }

    Names argumentsOf(const std::wstring_view spelled)
    {
        if (spelled.find(L'<') == std::wstring_view::npos)
            return {};
        for (const TextRange mark : argumentMarks(spelled))
        {
            if (spelled[mark.start] == L'<' && mark.length > 1)
                return splitArguments(spelled.substr(mark.start + 1, mark.length - 2));
        }
        return {};
    }

    std::wstring_view plainType(std::wstring_view spelled)
    {
        spelled = trimmed(spelled);
        while (!spelled.empty())
        {
            const std::size_t end = Syntax::endOfName(spelled, 0, Syntax::Languages::Cpp);
            const std::wstring_view word = spelled.substr(0, end);
            if (word != L"const" && word != L"volatile" && word != L"typename")
                break;
            spelled = trimmed(spelled.substr(end));
        }
        while (!spelled.empty())
        {
            if (spelled.back() == L'&' || spelled.back() == L'*')
            {
                spelled = trimmed(spelled.substr(0, spelled.size() - 1));
                continue;
            }
            const std::size_t start = Syntax::startOfName(spelled, spelled.size(), Syntax::Languages::Cpp);
            const std::wstring_view word = spelled.substr(start);
            if ((word != L"const" && word != L"volatile") || (start && spelled[start - 1] == L'&'))
                break;
            spelled = trimmed(spelled.substr(0, start));
        }
        return spelled;
    }

    Names splitArguments(const std::wstring_view text)
    {
        Names parts;
        std::size_t start = 0;
        for (const TextRange mark : argumentMarks(text))
        {
            if (text[mark.start] != L',')
                continue;
            parts.emplace_back(trimmed(text.substr(start, mark.start - start)));
            start = mark.end();
        }
        const std::wstring_view last = trimmed(text.substr(start));
        if (!last.empty())
            parts.emplace_back(last);
        return parts;
    }

    namespace
    {
        [[nodiscard]] std::pair<std::wstring_view, std::wstring_view> splitDefault(
            const std::wstring_view parameter)
        {
            if (parameter.find(L'=') != std::wstring_view::npos)
            {
                for (const TextRange mark : argumentMarks(parameter))
                {
                    if (parameter[mark.start] == L'=')
                    {
                        return { trimmed(parameter.substr(0, mark.start)),
                            trimmed(parameter.substr(mark.end())) };
                    }
                }
            }
            return { trimmed(parameter), {} };
        }
    }

    std::wstring_view withoutDefault(const std::wstring_view parameter)
    {
        return splitDefault(parameter).first;
    }

    std::wstring_view trimmed(std::wstring_view text)
    {
        trim(text);
        return text;
    }

    bool isBlank(const std::wstring_view line)
    {
        return trimmed(line).empty();
    }

    std::wstring slug(const std::wstring_view text)
    {
        std::wstring result;
        bool dash = false;
        for (const wchar_t current : bareName(text))
        {
            const wchar_t lower = lowerUnit(current);
            const bool keep = ClaFi::asciiLetter(lower) || ClaFi::asciiDigit(lower);
            if (keep)
            {
                if (dash && !result.empty())
                    result += L'-';
                dash = false;
                result += lower;
            }
            else
            {
                dash = true;
            }
        }
        return result;
    }

    std::optional<Reference> cutReference(std::wstring& text,
        const std::wstring_view name)
    {
        std::size_t at = text.find(k_see);
        while (at != std::wstring::npos)
        {
            const bool boundary = at == 0
                || !Syntax::isNameChar(text[at - 1], Syntax::Languages::Text);
            const std::size_t afterWord = at + k_see.size();
            // The words of a comment may break their line between the See and the stem.
            const bool spaced = afterWord < text.size()
                && (ClaFi::isHorizontalBlank(text[afterWord]) || text[afterWord] == L'\n');
            if (boundary && spaced)
            {
                std::wstring_view rest = std::wstring_view{ text }.substr(afterWord);
                rest = ClaFi::leftTrimmedView(rest, L" \t\n");
                rest = trimmed(rest);
                const std::size_t hash = rest.find(L'#');
                const std::wstring_view stem = trimmed(rest.substr(0, hash));
                const std::wstring_view anchor = hash == std::wstring_view::npos
                    ? std::wstring_view{}
                    : rest.substr(hash + 1);
                const bool stemFits = !stem.empty() && std::ranges::all_of(stem, isStemChar);
                const bool anchorFits = std::ranges::all_of(anchor, isAnchorChar)
                    && (hash == std::wstring_view::npos || !anchor.empty());
                if (stemFits && anchorFits)
                {
                    Reference reference = {
                        .note = std::wstring{ stem },
                        .anchor = anchor.empty() ? slug(name) : std::wstring{ anchor }
                    };
                    text = std::wstring{ trimmed(std::wstring_view{ text }.substr(0, at)) };
                    text.resize(ClaFi::rightTrimmedView(text, L" \t\n").size());
                    return reference;
                }
            }
            at = text.find(k_see, at + 1);
        }
        return std::nullopt;
    }

    namespace
    {
        struct TemplateParameter
        {
            std::wstring name;
            std::wstring defaultArgument;
        };

        using Parameters = std::vector<TemplateParameter>;

        // Each declaration takes an argument position, even when it has no name.
        [[nodiscard]] Parameters templateParameters(const std::wstring_view head)
        {
            Parameters parameters;
            for (const std::wstring& parameter : splitArguments(head))
            {
                const auto [declared, argument] = splitDefault(parameter);
                std::size_t end = declared.size();
                while (end && !Syntax::isNameChar(declared[end - 1], Syntax::Languages::Text))
                    --end;
                const std::size_t start = Syntax::startOfName(declared, end,
                    Syntax::Languages::Text);
                const std::wstring_view name = declared.substr(start, end - start);
                TemplateParameter& entry = parameters.emplace_back();
                if (start != 0 && name != L"typename" && name != L"class"
                    && !declared.substr(0, start).ends_with(k_scope))
                {
                    entry.name = name;
                }
                entry.defaultArgument = argument;
            }
            return parameters;
        }

        [[nodiscard]] Parameters parametersOf(const Type& type)
        {
            Names own = argumentsOf(bareName(type.name));
            if (own.empty())
                return templateParameters(type.templateParameters);
            Parameters parameters;
            for (std::wstring& name : own)
                parameters.push_back({ .name = std::move(name) });
            return parameters;
        }

        [[nodiscard]] Names namedParameters(Parameters parameters)
        {
            Names names;
            for (TemplateParameter& parameter : parameters)
            {
                if (!parameter.name.empty())
                    names.push_back(std::move(parameter.name));
            }
            return names;
        }

        [[nodiscard]] std::optional<std::size_t> baseParameter(
            const std::span<const TemplateParameter> parameters, const std::wstring_view base)
        {
            if (parameters.empty())
                return std::nullopt;
            const std::wstring head = withoutArguments(base);
            const std::wstring_view name = plainType(head);
            if (name.empty())
                return std::nullopt;
            const auto found = std::ranges::find(parameters, name, &TemplateParameter::name);
            if (found == parameters.end())
                return std::nullopt;
            return static_cast<std::size_t>(found - parameters.begin());
        }

        // A forwarded argument is read where it was supplied. The wrapper and its fixed
        // arguments are read where the wrapper is named.
        [[nodiscard]] BaseReading bindBase(const std::wstring_view base,
            const std::wstring_view scope, const std::wstring_view module,
            const std::span<const TemplateParameter> parameters, const BaseReading& owner,
            const std::size_t depth)
        {
            if (const std::optional<std::size_t> index = baseParameter(parameters, base))
            {
                if (*index < owner.arguments.size())
                    return owner.arguments[*index];
                return {};
            }

            BaseReading result{ std::wstring{ base }, scope, module };
            const std::size_t open = base.find(L'<');
            if (depth == k_maxBaseDepth || open == base.npos)
                return result;

            std::size_t start = open + 1;
            for (const std::wstring& argument : argumentsOf(base))
            {
                BaseReading bound = bindBase(argument, scope, module, parameters, owner, depth + 1);
                const std::size_t at = result.spelling.find(argument, start);
                if (!bound.spelling.empty() && bound.spelling != argument)
                    result.spelling.replace(at, argument.size(), bound.spelling);
                start = at + (bound.spelling.empty() ? argument.size() : bound.spelling.size());
                result.arguments.push_back(std::move(bound));
            }
            return result;
        }
    }

    Names templateParameterNames(const std::wstring_view parameters)
    {
        return namedParameters(templateParameters(parameters));
    }

    Names parameterNames(const Type& type)
    {
        return namedParameters(parametersOf(type));
    }

    bool BaseReading::hasArgumentList() const
    {
        return !arguments.empty() || bareName(spelling).find(L'<') != std::wstring_view::npos;
    }

    std::optional<BaseReading> readBase(const Type& type, const BaseReading& owner,
        const std::wstring_view base, const std::wstring_view scope)
    {
        const Parameters parameters = parametersOf(type);
        BaseReading expanded;
        const bool expand = owner.arguments.size() < parameters.size() && owner.hasArgumentList();
        if (expand)
        {
            expanded = owner.arguments.empty()
                ? bindBase(owner.spelling, owner.scope, owner.module, {}, {}, 0)
                : owner;
            // A default can forward an earlier argument from a different scope.
            for (std::size_t i = expanded.arguments.size(); i < parameters.size(); ++i)
            {
                const std::wstring& argument = parameters[i].defaultArgument;
                if (argument.empty())
                    break;
                expanded.arguments.push_back(bindBase(argument, type.enclosingScope(), type.module,
                    std::span{ parameters }.first(i), expanded, 0));
            }
        }
        BaseReading reading = bindBase(base, scope, type.module, parameters,
            expand ? expanded : owner, 0);
        if (reading.spelling.empty())
            return std::nullopt;
        return reading;
    }

    bool isTemplateParameter(const Type& type, const std::wstring_view spelled)
    {
        return baseParameter(parametersOf(type), spelled).has_value();
    }
}
