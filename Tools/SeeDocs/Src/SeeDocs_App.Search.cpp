module SeeDocs_App.Search;

import SeeDocs_App.Database;
import SeeDocs_App.Notes;
import SeeDocs_App.Pages;
import SeeDocs_App.Surface;

import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace SeeDocs_App
{
    using namespace ClaFi;

    namespace
    {
        constexpr std::wstring_view k_scope = L"::";
        constexpr wchar_t k_space = L' ';
        constexpr wchar_t k_anchorMark = L'#';
        constexpr std::wstring_view k_destructorMark = L"~";
        constexpr std::wstring_view k_sentenceEnd = L". ";
        constexpr std::wstring_view k_noteJoin = L" › ";
        constexpr std::wstring_view k_searchWord = L"search";
        constexpr std::wstring_view k_controlWord = L"control";
        constexpr std::wstring_view k_headerWord = L"header";
        constexpr std::size_t k_maxRowsPerProject = 200;   // per section
        constexpr std::size_t k_hintLines = 3;       // the most lines a hint cell shows

        // Where a word of a name starts: after _, :, . or /, at a capital after a lower-case
        // letter or a digit, and at the last capital of a run before a lower-case letter - the P
        // of HTMLParser.
        [[nodiscard]] bool isWordStart(const std::wstring_view name, const std::size_t at)
        {
            if (at == 0)
                return true;
            const wchar_t previous = name[at - 1];
            if (previous == L'_' || previous == L':' || previous == L'.'
                || previous == k_folderSeparator)
            {
                return true;
            }
            const wchar_t current = name[at];
            if (!std::iswupper(current))
                return false;
            if (std::iswlower(previous) || std::iswdigit(previous))
                return true;
            return std::iswupper(previous) && at + 1 < name.size() && std::iswlower(name[at + 1]);
        }

        // A query of two parts: the owner it names and the name, cut at its last ::, else at its
        // last space.
        struct QueryParts
        {
            std::wstring owner;
            std::wstring name;
        };

        [[nodiscard]] std::optional<QueryParts> splitOwnerAndName(const std::wstring_view query)
        {
            std::size_t cut = query.rfind(k_scope);
            std::size_t width = k_scope.size();
            if (cut == std::wstring_view::npos)
            {
                cut = query.rfind(k_space);
                width = 1;
            }
            if (cut == std::wstring_view::npos)
                return std::nullopt;
            const std::wstring_view owner = trimmed(query.substr(0, cut));
            const std::wstring_view name = trimmed(query.substr(cut + width));
            if (owner.empty() || name.empty())
                return std::nullopt;
            return QueryParts{ std::wstring{ owner }, std::wstring{ name } };
        }

        // In the folder or one under it - a folder is not in itself; the empty folder holds all.
        [[nodiscard]] bool isInSearchFolder(const NamedEntry& entry, const std::wstring_view folder)
        {
            if (folder.empty())
                return true;
            const std::wstring_view path = entry.folder;
            if (path == folder)
                return entry.kind != NameKind::Folder;
            return standsUnder(path, folder);
        }

        [[nodiscard]] std::wstring footnoteReferenceKey(const std::wstring_view note,
            const std::wstring_view anchor)
        {
            std::wstring result{ note };
            result += k_anchorMark;
            result += anchor;
            return result;
        }

        // Runs

        [[nodiscard]] Run plain(std::wstring text, std::wstring link = {})
        {
            return {
                .text = std::move(text),
                .style = RunStyle::Plain,
                .link = std::move(link)
            };
        }

        [[nodiscard]] Run muted(std::wstring text)
        {
            return {
                .text = std::move(text),
                .style = RunStyle::Muted,
                .link = {}
            };
        }

        void resolveRowLinks(Runs& runs, const std::size_t project,
            const SearchLinkResolver& resolveLink)
        {
            for (Run& run : runs)
            {
                if (!run.link.empty())
                    run.link = resolveLink(project, run.link);
            }
        }

        [[nodiscard]] std::wstring plainTextFromRuns(const Runs& runs)
        {
            std::wstring words;
            for (const Run& run : runs)
                words += run.text;
            return words;
        }

        [[nodiscard]] std::optional<TextRange> firstMatch(const std::wstring_view words,
            const Searcher& searcher)
        {
            std::vector<TextRange> found;
            searcher.findMatches(words, found);
            if (found.empty())
                return std::nullopt;
            return found.front();
        }

        // Slice the displayed runs so a sentence can start or end inside a marked passage.
        [[nodiscard]] Runs sentenceAt(const Runs& runs, const std::wstring_view words,
            const TextRange& match)
        {
            const std::size_t before = words.substr(0, match.start).rfind(k_sentenceEnd);
            const std::size_t start = before == std::wstring_view::npos
                ? 0 : before + k_sentenceEnd.size();
            const std::size_t after = words.find(k_sentenceEnd, match.end());
            const std::size_t end = after == std::wstring_view::npos ? words.size() : after + 1;
            const std::wstring_view sentence = trimmed(words.substr(start, end - start));
            if (sentence.empty())
                return {};
            const TextRange range{ static_cast<std::size_t>(sentence.data() - words.data()),
                sentence.size() };
            Runs result;
            std::size_t at = 0;
            for (const Run& run : runs)
            {
                const TextRange part = range.overlap({ at, run.text.size() });
                if (part.hasText())
                {
                    result.push_back({
                        .text = std::wstring{ part.viewOf(words) },
                        .style = run.style
                    });
                }
                at += run.text.size();
            }
            return result;
        }

        // A child heading starts its own search result.
        [[nodiscard]] std::optional<Runs> matchingNoteExcerpt(const NoteSection& section,
            const Searcher& searcher)
        {
            const bool headingMatches = firstMatch(plainTextFromRuns(noteRunsOf(section.heading)),
                searcher).has_value();
            Runs first;
            for (const NoteBlock& block : noteBlocks(section.lines))
            {
                if (block.kind == NoteBlockKind::Heading)
                    break;
                if (block.kind == NoteBlockKind::Blank)
                    continue;
                const Runs runs = noteRunsOf(block);
                const std::wstring words = plainTextFromRuns(runs);
                if (const std::optional<TextRange> match = firstMatch(words, searcher))
                    return sentenceAt(runs, words, *match);
                if (headingMatches && first.empty())
                    first = sentenceAt(runs, words, { 0, 0 });
            }
            if (headingMatches)
                return first;
            return std::nullopt;
        }

        // The page's sections

        // Each project has one group. Counts include matches beyond the row limit.
        struct SearchResultSection
        {
            std::wstring heading;
            TableColumns columns;
            std::vector<TableGroup> groupsByProject;
            std::vector<std::size_t> matchCountsByProject;
        };

        [[nodiscard]] TableColumn column(std::wstring name, const bool fills = false)
        {
            return { .name = std::move(name), .fills = fills, .hint = false, .maxLines = 0 };
        }

        // Where the rows' hints stand, each cut to a few lines.
        [[nodiscard]] TableColumn hintColumn()
        {
            return { .name = L"Hint", .fills = true, .hint = false, .maxLines = k_hintLines };
        }

        [[nodiscard]] SearchResultSection makeResultSection(std::wstring heading,
            TableColumns columns, const std::size_t projectCount)
        {
            return {
                .heading = std::move(heading),
                .columns = std::move(columns),
                .groupsByProject = std::vector<TableGroup>(projectCount),
                .matchCountsByProject = std::vector<std::size_t>(projectCount, 0)
            };
        }

        // Where a name of each kind is listed on the page, by the kind's place in NameKind.
        constexpr auto k_nameHeadings = std::to_array<std::wstring_view>({
            L"Types",
            L"Folders",
            L"Modules",
            L"Functions",
            L"Constants",
            L"Properties",
            L"Events",
            L"Methods",
            L"Fields",
            L"Members"
        });

        [[nodiscard]] TableColumns columnsOf(const NameKind kind)
        {
            switch (kind)
            {
                case NameKind::Type:
                    return { column(L"Name"), column(L"Kind"), column(L"Module"),
                        hintColumn() };
                case NameKind::Folder:
                    return { column(L"Folder"), column(L"Path", true) };
                case NameKind::Module:
                    return { column(L"Module"), column(L"Folder", true) };
                case NameKind::Function:
                case NameKind::Constant:
                    return { column(L"Name"), column(L"Module"), hintColumn() };
                case NameKind::Property:
                case NameKind::Event:
                case NameKind::Method:
                case NameKind::Field:
                case NameKind::Member:
                    break;
            }
            return { column(L"Name"), hintColumn() };
        }

        // A name's first cell: a member's type before it, muted, and the name as code, linked.
        [[nodiscard]] Runs nameCell(const NamedEntry& entry)
        {
            Runs runs;
            if (entry.type && entry.kind != NameKind::Type)
                runs.push_back(muted(entry.type->name + std::wstring{ k_scope }));
            runs.push_back({
                .text = entry.name,
                .style = RunStyle::Code,
                .link = entry.link
            });
            return runs;
        }

        [[nodiscard]] Runs hintCell(const Surface& surface, const NamedEntry& entry)
        {
            if (!entry.comment)
                return {};
            return hintRunsOf(surface, *entry.comment, entry.scope);
        }

        // Add the folder only when the row does not already show it.
        void qualifyDuplicateName(TableRow& row, const SearchedProject& project,
            const NamedEntry& entry)
        {
            const bool showsLocation = entry.kind == NameKind::Folder
                || entry.kind == NameKind::Module;
            if (entry.hasDuplicateName && !showsLocation)
                row.qualifiers = { { muted(treePath(project.name, entry.folder)) } };
        }

        [[nodiscard]] TableRow nameRow(const SearchedProject& project, const NameHit& hit)
        {
            const Surface& surface = *project.surface;
            const NamedEntry& entry = *hit.entry;
            TableRow row;
            row.cells.push_back(nameCell(entry));
            switch (entry.kind)
            {
                case NameKind::Folder:
                case NameKind::Module:
                    row.cells.push_back({ muted(treePath(project.name, entry.folder)) });
                    break;
                case NameKind::Type:
                    row.type = entry.type;
                    row.cells.push_back({ muted(std::wstring{ entry.kindLabel }) });
                    [[fallthrough]];
                case NameKind::Function:
                case NameKind::Constant:
                    row.cells.push_back({ Run{
                        .text = entry.module->shownName,
                        .style = RunStyle::Plain,
                        .link = moduleLink(entry.folder, entry.module->name)
                    } });
                    [[fallthrough]];
                case NameKind::Property:
                case NameKind::Event:
                case NameKind::Method:
                case NameKind::Field:
                case NameKind::Member:
                    row.cells.push_back(hintCell(surface, entry));
                    break;
            }
            qualifyDuplicateName(row, project, entry);
            return row;
        }

        void addSearchResult(SearchResultSection& results, const std::size_t project, TableRow row,
            const SearchLinkResolver& resolveLink)
        {
            ++results.matchCountsByProject[project];
            TableRows& rows = results.groupsByProject[project].rows;
            if (rows.size() == k_maxRowsPerProject)
                return;
            for (Runs& cell : row.cells)
                resolveRowLinks(cell, project, resolveLink);
            rows.push_back(std::move(row));
        }

        // The names of the project holding the words, each in its kind's section, best first.
        void gatherNames(std::vector<SearchResultSection>& sections, const SearchedProject& project,
            const std::size_t index, const NameHits& hits, const SearchLinkResolver& resolveLink)
        {
            for (const NameHit& hit : hits)
            {
                const std::size_t kind = static_cast<std::size_t>(hit.entry->kind);
                addSearchResult(sections[kind], index, nameRow(project, hit), resolveLink);
            }
        }

        // The declarations whose hints hold the words and whose names do not, in the tree's order.
        void gatherHints(SearchResultSection& section, const SearchedProject& project,
            const std::size_t index, const NameHits& hits, const Searcher& searcher,
            const SearchLinkResolver& resolveLink)
        {
            std::unordered_set<const NamedEntry*> named;
            for (const NameHit& hit : hits)
                named.insert(hit.entry);
            for (const NamedEntry& entry : project.index->entries())
            {
                if (!entry.comment || named.contains(&entry))
                    continue;
                if (!isInSearchFolder(entry, project.folder))
                    continue;
                const Lines lines = splitLines(entry.comment->text, LineBreaks::LfOnly);
                if (!std::ranges::any_of(noteBlocks(lines), [&](const NoteBlock& block) {
                    return firstMatch(plainTextFromRuns(noteRunsOf(block)), searcher).has_value();
                }))
                {
                    continue;
                }
                TableRow row;
                if (entry.kind == NameKind::Type)
                    row.type = entry.type;
                row.cells.push_back(nameCell(entry));
                row.cells.push_back(hintCell(*project.surface, entry));
                qualifyDuplicateName(row, project, entry);
                addSearchResult(section, index, std::move(row), resolveLink);
            }
        }

        // The footnote sections holding the words, in the folder's order: where each stands, linked
        // to the declaration it belongs to, and the sentence the words stand in.
        void gatherFootnotes(SearchResultSection& section, const SearchedProject& project,
            const std::size_t index, const Searcher& searcher,
            const SearchLinkResolver& resolveLink)
        {
            Notes& notes = *project.notes;
            for (const std::wstring& stem : notes.stems())
            {
                const Note* note = notes.findNote(stem);
                if (!note)
                    continue;
                for (const NoteSection& noteSection : note->sections)
                {
                    // A section stands where its declaration does, and one with none in the
                    // project alone.
                    const NamedEntry* owner = project.index->footnoteOwner(note->stem, noteSection);
                    const bool searched = owner
                        ? isInSearchFolder(*owner, project.folder)
                        : project.folder.empty();
                    if (!searched)
                        continue;
                    const std::optional<Runs> words = matchingNoteExcerpt(noteSection, searcher);
                    if (!words.has_value())
                        continue;
                    Runs where = { muted(note->stem + std::wstring{ k_noteJoin }), Run{
                        .text = noteSection.heading,
                        .style = RunStyle::Plain,
                        .link = owner ? owner->link : std::wstring{}
                    } };
                    TableRow row;
                    row.cells.push_back(std::move(where));
                    row.cells.push_back(linkNames(*project.surface, *words, {}));
                    addSearchResult(section, index, std::move(row), resolveLink);
                }
            }
        }

        [[nodiscard]] std::wstring formatResultCount(const std::size_t kept, const std::size_t total)
        {
            const std::wstring elements = std::to_wstring(total)
                + (total == 1 ? L" element" : L" elements");
            if (kept == total)
                return elements;
            return std::to_wstring(kept) + L" of " + elements;
        }

        // A section with rows, a group per project with any where there are several, each
        // labeled with its project's name.
        void appendResultSection(Page& page, SearchResultSection& results,
            const SearchedProjects& projects)
        {
            std::size_t kept = 0;
            std::size_t total = 0;
            Section section;
            section.kind = SectionKind::Table;
            section.heading = { plain(results.heading) };
            section.table.columns = std::move(results.columns);
            section.table.header = false;
            for (std::size_t i = 0; i != results.groupsByProject.size(); ++i)
            {
                TableGroup& group = results.groupsByProject[i];
                if (group.rows.empty())
                    continue;
                kept += group.rows.size();
                total += results.matchCountsByProject[i];
                if (projects.size() > 1)
                    group.label = { plain(std::wstring{ projects[i].name }) };
                section.table.groups.push_back(std::move(group));
            }
            if (kept == 0)
                return;
            section.tooltip = formatResultCount(kept, total);
            page.sections.push_back(std::move(section));
        }

        [[nodiscard]] Run searchScopeRun(const SearchedProjects& projects)
        {
            if (projects.size() != 1)
                return plain(L"the projects open");
            const SearchedProject& project = projects.front();
            if (!project.folder.empty())
                return plain(folderNameOf(project.folder), std::wstring{ project.folder });
            return plain(std::wstring{ project.name }, project.home);
        }
    }

    // SearchIndex

    // **The tree's own order**: the folders as the tree lists them, each folder's modules, each
    // module's types with their members, then its functions and its constants.
    SearchIndex::SearchIndex(const Surface& surface, const ContentsFolders& folders)
    {
        addFolders(folders);
        for (const ContentsFolder& folder : folders)
        {
            for (const ContentsModule& module : folder.modules)
                addModule(surface, folder, module);
        }
        markDuplicateNames();
    }

    NameHits SearchIndex::findNames(const std::wstring_view query, const std::size_t limit) const
    {
        const std::wstring_view typed = trimmed(query);
        Searcher whole;
        whole.setQuery(typed, SearchMode::Phrase);
        if (whole.empty())
            return {};
        const std::optional<QueryParts> parts = splitOwnerAndName(typed);
        Searcher ownerPart;
        Searcher namePart;
        // **A member a type's page lists is the type's to find**: one of a base the first part
        // names exactly stands after the type's own.
        std::unordered_set<const Type*> ownerTypes;
        if (parts.has_value())
        {
            ownerPart.setQuery(parts->owner, SearchMode::Phrase);
            namePart.setQuery(parts->name, SearchMode::Phrase);
            ownerTypes = matchingTypesAndBases(ownerPart);
        }

        // A hit, how well its owner holds a two-part query's first part, and where it stands.
        struct RankedNameHit
        {
            NameHit hit;
            NameMatchRank ownerRank{ NameMatchRank::Exact };
            std::size_t entryIndex{ 0 };
        };

        std::vector<TextRange> matchRanges;
        std::vector<RankedNameHit> ranked;
        for (std::size_t i = 0; i != m_entries.size(); ++i)
        {
            const NamedEntry& entry = m_entries[i];
            std::optional<NameMatch> best;
            std::size_t bestNameIndex = 0;
            const Searcher* matchingSearcher = &whole;
            NameMatchRank ownerRank = NameMatchRank::Exact;
            const std::size_t nameCount = entry.alternateNames.size() + 1;   // the shown one first
            const auto nameAt = [&entry](const std::size_t nameIndex) -> std::wstring_view {
                return nameIndex == 0 ? std::wstring_view{ entry.name }
                    : entry.alternateNames[nameIndex - 1];
            };
            for (std::size_t nameIndex = 0; nameIndex != nameCount; ++nameIndex)
            {
                const std::optional<NameMatch> match = whole.matchName(nameAt(nameIndex),
                    matchRanges, isWordStart);
                if (match && (!best || match->rank < best->rank))
                {
                    best = match;
                    bestNameIndex = nameIndex;
                }
            }
            if (parts.has_value())
            {
                std::optional<NameMatch> owner = ownerPart.matchName(entry.owner,
                    matchRanges, isWordStart);
                if (entry.function)
                {
                    for (const FreeFunction* free : entry.function->overloads)
                    {
                        if (free->nameSpace == entry.owner)
                        {
                            continue;
                        }
                        const auto match = ownerPart.matchName(free->nameSpace,
                            matchRanges, isWordStart);
                        if (match && (!owner || match->rank < owner->rank))
                        {
                            owner = match;
                        }
                    }
                }
                if (!owner && entry.kind != NameKind::Type && ownerTypes.contains(entry.type))
                    owner = NameMatch{};
                for (std::size_t nameIndex = 0; owner && nameIndex != nameCount; ++nameIndex)
                {
                    const std::optional<NameMatch> match = namePart.matchName(nameAt(nameIndex),
                        matchRanges, isWordStart);
                    const bool better = match
                        && (!best || match->rank < best->rank
                            || (match->rank == best->rank && owner->rank < ownerRank));
                    if (!better)
                        continue;
                    best = match;
                    bestNameIndex = nameIndex;
                    matchingSearcher = &namePart;
                    ownerRank = owner->rank;
                }
            }
            if (!best)
                continue;

            NameHit hit = {
                .entry = &entry,
                .rank = best->rank,
                .range = best->range
            };
            if (bestNameIndex != 0)
            {
                matchingSearcher->findMatches(entry.name, matchRanges);
                if (matchRanges.empty())
                    hit.range.reset();
                else
                    hit.range->start = matchRanges.front().start;
            }
            ranked.push_back({ .hit = hit, .ownerRank = ownerRank, .entryIndex = i });
        }

        // **Best first**: by how the name holds the words, then how its owner holds a two-part
        // query's first part, types before folders and modules before the rest, the shorter name,
        // and the tree's own order.
        std::ranges::sort(ranked, [](const RankedNameHit& left, const RankedNameHit& right) {
            const auto key = [](const RankedNameHit& value) {
                return std::tuple{
                    value.hit.rank,
                    value.ownerRank,
                    value.hit.entry->kind,
                    value.hit.entry->name.size(),
                    value.entryIndex
                };
            };
            return key(left) < key(right);
        });

        NameHits result;
        result.reserve(std::min(limit, ranked.size()));
        for (const RankedNameHit& value : ranked)
        {
            if (result.size() == limit)
                break;
            result.push_back(value.hit);
        }
        return result;
    }

    const NamedEntry* SearchIndex::footnoteOwner(const std::wstring_view note,
        const NoteSection& section) const
    {
        const FootnoteOwnerIndices::const_iterator named = m_ownersByHeading.find(section.heading);
        if (named != m_ownersByHeading.end())
            return &m_entries[named->second];
        const FootnoteOwnerIndices::const_iterator cited = m_ownersByReference.find(
            footnoteReferenceKey(note, section.anchor));
        if (cited != m_ownersByReference.end())
            return &m_entries[cited->second];
        return nullptr;
    }

    // Every folder on the way to one with modules is a folder, whether or not it holds modules of
    // its own, each once, in the order the folders read; the root is the project's home and no
    // name.
    void SearchIndex::addFolders(const ContentsFolders& folders)
    {
        std::unordered_set<std::wstring> added;
        for (const ContentsFolder& folder : folders)
        {
            forEachFolderPrefix(folder.path, [&](const std::wstring& folderPath,
                std::wstring_view name) {
                if (!added.insert(folderPath).second)
                    return;
                addEntry({
                    .kind = NameKind::Folder,
                    .kindLabel = L"folder",
                    .name = std::wstring{ name },
                    .alternateNames = { folderPath },
                    .owner = folderOf(folderPath),
                    .scope = {},
                    .type = nullptr,
                    .module = nullptr,
                    .folder = folderPath,
                    .comment = nullptr,
                    .link = folderPath
                });
            });
        }
    }

    // A function is one name however many overloads it has, its hint the first commented one's.
    void SearchIndex::addModule(const Surface& surface, const ContentsFolder& folder,
        const ContentsModule& module)
    {
        addEntry({
            .kind = NameKind::Module,
            .kindLabel = module.header ? k_headerWord : std::wstring_view{ L"module" },
            .name = module.shownName,
            .alternateNames = module.header ? Names{ module.name } : Names{},
            .owner = folder.path,
            .scope = {},
            .type = nullptr,
            .module = &module,
            .folder = folder.path,
            .comment = nullptr,
            .link = moduleLink(folder.path, module.name)
        });
        for (const Type* type : module.types)
            addType(surface, folder, module, *type);

        for (const FunctionGroup& group : module.functions)
        {
            const FreeFunction& free = group.leading();
            const Function& function = free.function;
            addEntry({
                .kind = NameKind::Function,
                .kindLabel = L"function",
                .name = function.name,
                .alternateNames = {},
                .owner = free.nameSpace,
                .scope = free.nameSpace,
                .type = nullptr,
                .module = &module,
                .function = &group,
                .folder = folder.path,
                .comment = &function.comment,
                .link = exportLink(module, function.name)
            });
        }
        for (const Variable* variable : module.constants)
        {
            addEntry({
                .kind = NameKind::Constant,
                .kindLabel = variable->field.isConstant ? std::wstring_view{ L"constant" }
                    : std::wstring_view{ L"variable" },
                .name = variable->field.name,
                .alternateNames = {},
                .owner = variable->nameSpace,
                .scope = variable->nameSpace,
                .type = nullptr,
                .module = &module,
                .folder = folder.path,
                .comment = &variable->field.comment,
                .link = exportLink(module, variable->field.name)
            });
        }
    }

    // **A type's members are the ones its page lists**: a private one is no member of the surface,
    // a constructor and a destructor are the type's own, a property's getter and setter are the
    // property, and an override with no words of its own is its base's method - the base's row
    // stands for it.
    void SearchIndex::addType(const Surface& surface, const ContentsFolder& folder,
        const ContentsModule& module, const Type& type)
    {
        const auto member = [&](const NameKind kind, const std::wstring_view word,
            const std::wstring& name, const Comment& comment) {
            return NamedEntry{
                .kind = kind,
                .kindLabel = word,
                .name = name,
                .alternateNames = {},
                .owner = type.qualifiedName,
                .scope = type.qualifiedName,
                .type = &type,
                .module = &module,
                .folder = folder.path,
                .comment = &comment,
                .link = memberLink(type, name)
            };
        };

        addEntry({
            .kind = NameKind::Type,
            .kindLabel = type.isControl ? k_controlWord : typeKindName(type.kind),
            .name = type.name,
            .alternateNames = {},
            .owner = std::wstring{ type.enclosingScope() },
            .scope = type.qualifiedName,
            .type = &type,
            .module = &module,
            .folder = folder.path,
            .comment = &type.comment,
            .link = typeLink(type)
        });

        for (const Property& property : type.properties)
        {
            if (property.access != Access::Private)
                addEntry(member(NameKind::Property, L"property", property.name, property.comment));
        }
        for (const Event& event : type.events)
        {
            if (event.access == Access::Private)
                continue;
            NamedEntry entry = member(NameKind::Event, L"event", event.alias, event.comment);
            entry.alternateNames = { event.type, event.method };
            addEntry(std::move(entry));
        }

        const TypeList& bases = m_baseTypesByType.emplace(&type,
            resolvedBasesOf(surface, type)).first->second;
        std::unordered_set<std::wstring> inherited;
        for (const Type* base : bases)
        {
            for (const Function& function : base->functions)
            {
                if (function.access != Access::Private && !function.isDeleted)
                    inherited.insert(function.overloadKey);
            }
        }
        const std::wstring_view bare = bareName(type.name);
        for (const std::wstring_view name : methodNames(type))
        {
            if (name == bare || name.starts_with(k_destructorMark))
                continue;
            const Comment* comment = nullptr;
            bool allInherited = true;
            for (const Function& function : type.functions)
            {
                if (function.name != name || function.access == Access::Private)
                    continue;
                if (!inherited.contains(function.overloadKey))
                    allInherited = false;
                if (!comment || (comment->text.empty() && !function.comment.text.empty()))
                    comment = &function.comment;
            }
            if (!comment || (allInherited && comment->text.empty()))
                continue;
            addEntry(member(NameKind::Method, L"method", std::wstring{ name }, *comment));
        }

        for (const Field& field : type.fields)
        {
            if (field.access != Access::Private)
                addEntry(member(NameKind::Field, L"field", field.name, field.comment));
        }
        for (const EnumMember& enumMember : type.members)
            addEntry(member(NameKind::Member, L"member", enumMember.name, enumMember.comment));
    }

    void SearchIndex::addEntry(NamedEntry entry)
    {
        indexFootnoteOwner(entry, m_entries.size());
        m_entries.push_back(std::move(entry));
    }

    // Event footnotes use the event type name even when the row displays its alias.
    void SearchIndex::indexFootnoteOwner(const NamedEntry& entry, const std::size_t index)
    {
        if (!entry.comment)
            return;
        const bool event = entry.kind == NameKind::Event;
        const std::wstring_view citedName = event
            ? std::wstring_view{ entry.alternateNames.front() }
            : std::wstring_view{ entry.name };
        if (const std::optional<Reference>& reference = entry.comment->reference)
        {
            const std::wstring anchor = reference->anchor.empty()
                ? slug(citedName)
                : reference->anchor;
            m_ownersByReference.try_emplace(footnoteReferenceKey(reference->note, anchor), index);
        }
        const bool isMember = entry.type && entry.kind != NameKind::Type;
        const std::wstring heading = isMember
            ? footnoteHeading(entry.type->name, citedName)
            : std::wstring{ citedName };
        m_ownersByHeading.try_emplace(heading, index);
    }

    // **A name is what tells it apart from the others of its kind**: a folder's own name, a
    // module's, a type's qualified name, and a member or an export with its owner's before it.
    void SearchIndex::markDuplicateNames()
    {
        const auto identity = [](const NamedEntry& entry) {
            std::wstring result = std::to_wstring(static_cast<int>(entry.kind));
            result += k_space;
            switch (entry.kind)
            {
                case NameKind::Type:
                    result += entry.type->qualifiedName;
                    break;
                case NameKind::Folder:
                    result += entry.name;
                    break;
                case NameKind::Module:
                    result += entry.module->name;
                    break;
                case NameKind::Function:
                case NameKind::Constant:
                    result.append(entry.module->name).append(k_scope).append(entry.name);
                    break;
                case NameKind::Property:
                case NameKind::Event:
                case NameKind::Method:
                case NameKind::Field:
                case NameKind::Member:
                    result.append(entry.type->qualifiedName).append(k_scope).append(entry.name);
                    break;
            }
            return result;
        };
        std::vector<std::wstring> identities;
        identities.reserve(m_entries.size());
        std::unordered_map<std::wstring_view, std::size_t> counts;
        for (const NamedEntry& entry : m_entries)
            identities.push_back(identity(entry));
        for (const std::wstring& each : identities)
            ++counts[each];
        for (std::size_t i = 0; i != m_entries.size(); ++i)
            m_entries[i].hasDuplicateName = counts[identities[i]] > 1;
    }

    std::unordered_set<const Type*> SearchIndex::matchingTypesAndBases(const Searcher& owner) const
    {
        std::unordered_set<const Type*> result;
        std::vector<TextRange> matchRanges;
        for (const NamedEntry& entry : m_entries)
        {
            if (entry.kind != NameKind::Type)
                continue;
            const std::optional<NameMatch> match = owner.matchName(entry.name,
                matchRanges, isWordStart);
            if (!match || match->rank != NameMatchRank::Exact)
                continue;
            result.insert(entry.type);
            const TypeList& bases = m_baseTypesByType.at(entry.type);
            result.insert(bases.begin(), bases.end());
        }
        return result;
    }

    Page searchPage(const SearchedProjects& projects, const std::wstring_view query,
        const SearchLinkResolver& resolveLink)
    {
        const std::wstring_view typed = trimmed(query);
        Searcher whole;
        whole.setQuery(typed, SearchMode::Phrase);
        const std::size_t count = projects.size();

        std::vector<SearchResultSection> sections;
        for (std::size_t kind = 0; kind != k_nameHeadings.size(); ++kind)
        {
            sections.push_back(makeResultSection(std::wstring{ k_nameHeadings[kind] },
                columnsOf(static_cast<NameKind>(kind)), count));
        }
        SearchResultSection hints = makeResultSection(L"In hints",
            { column(L"Name"), hintColumn() }, count);
        SearchResultSection footnotes = makeResultSection(L"In footnotes",
            { column(L"Section"), column(L"Words", true) }, count);
        for (std::size_t i = 0; i != count && !whole.empty(); ++i)
        {
            const SearchedProject& project = projects[i];
            NameHits hits = project.index->findNames(typed);
            std::erase_if(hits, [&project](const NameHit& hit) {
                return !isInSearchFolder(*hit.entry, project.folder);
            });
            gatherNames(sections, project, i, hits, resolveLink);
            gatherHints(hints, project, i, hits, whole, resolveLink);
            gatherFootnotes(footnotes, project, i, whole, resolveLink);
        }

        Page page;
        page.kind = PageKind::Search;
        page.title = std::wstring{ typed };
        page.badges = { muted(std::wstring{ k_searchWord }) };
        for (SearchResultSection& section : sections)
            appendResultSection(page, section, projects);
        appendResultSection(page, hints, projects);
        appendResultSection(page, footnotes, projects);
        Run place = searchScopeRun(projects);
        if (page.sections.empty())
            page.lead = { plain(L"Nothing was found in "), std::move(place) };
        else
            page.lead = { plain(L"Found in "), std::move(place), plain(L":") };
        return page;
    }

    // **A word a part**: a query cut at :: reads as its two parts, as a query cut at a space does.
    std::wstring highlightQuery(const std::wstring_view query)
    {
        const std::wstring_view typed = trimmed(query);
        const std::optional<QueryParts> parts = splitOwnerAndName(typed);
        return parts.has_value() ? parts->owner + L' ' + parts->name : std::wstring{ typed };
    }
}
