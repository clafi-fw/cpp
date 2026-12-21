module SeeDocs_App.Notes;

import SeeDocs_App.Surface;

import ClaFi.Documents.TextFile;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App
{
    using namespace ClaFi;

    bool isCodeLine(const std::wstring_view line)
    {
        return line.starts_with(k_codeFence) && !isBlank(line);
    }

    bool isBulletLine(const std::wstring_view line)
    {
        return line.starts_with(k_bulletMark);
    }

    std::wstring joinedLines(const Lines& lines)
    {
        std::wstring result;
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            if (i != 0)
                result += L'\n';
            result += lines[i];
        }
        return result;
    }

    void trimBlankLines(Lines& lines)
    {
        while (!lines.empty() && isBlank(lines.back()))
            lines.pop_back();
        std::size_t leading = 0;
        while (leading < lines.size() && isBlank(lines[leading]))
            ++leading;
        lines.erase(lines.begin(), lines.begin() + static_cast<std::ptrdiff_t>(leading));
    }

    namespace
    {
        constexpr std::wstring_view k_noteExtension = L".md";
        constexpr std::wstring_view k_readMeStem = L"README";
        constexpr wchar_t k_headingMark = L'#';
        constexpr std::size_t k_titleLevel = 1;
    }

    // A name the owner's own is the owner's: a type's footnote is headed by the type alone.
    std::wstring footnoteHeading(const std::wstring_view owner, const std::wstring_view name)
    {
        if (owner.empty() || owner == name)
            return std::wstring{ name };
        return std::wstring{ owner } + L" " + std::wstring{ name };
    }

    std::size_t headingLevel(const std::wstring_view line)
    {
        std::size_t level = 0;
        while (level < line.size() && line[level] == k_headingMark)
            ++level;
        const bool heading = level != 0 && (level == line.size() || line[level] == L' ');
        return heading ? level : 0;
    }

    std::size_t sectionLevel(const std::wstring_view line)
    {
        const std::size_t level = headingLevel(line);
        return level > k_titleLevel ? level : 0;
    }

    NoteBlocks noteBlocks(const Lines& lines)
    {
        NoteBlocks blocks;
        std::size_t i = 0;
        while (i < lines.size())
        {
            NoteBlock& block = blocks.emplace_back();
            block.first = i;
            const std::wstring_view line = lines[i++];
            if (isBlank(line))
            {
                block.end = i;
                continue;
            }

            const bool heading = headingLevel(line) != 0;
            if (heading || isCodeLine(line))
            {
                block.kind = heading ? NoteBlockKind::Heading : NoteBlockKind::Code;
                block.flowed = line;
            }
            else
            {
                const bool bullet = isBulletLine(line);
                block.kind = bullet ? NoteBlockKind::Bullet : NoteBlockKind::Paragraph;
                if (bullet)
                    block.flowed = k_bulletMark;
                block.flowed += trimmed(bullet ? line.substr(k_bulletMark.size()) : line);
                while (i < lines.size() && !isBlank(lines[i]))
                {
                    const std::wstring_view next = lines[i];
                    if (bullet ? !next.starts_with(k_bulletFollow)
                        : headingLevel(next) != 0 || isBulletLine(next))
                    {
                        break;
                    }
                    block.flowed += L' ';
                    block.flowed += trimmed(next);
                    ++i;
                }
            }
            block.end = i;
        }
        return blocks;
    }

    std::optional<SectionRange> nextSection(const std::size_t start, const std::size_t count,
        const std::function<std::wstring_view(std::size_t)>& lineAt,
        const std::optional<std::wstring_view> anchor, const std::size_t endLevel)
    {
        for (std::size_t i = start; i < count; ++i)
        {
            const std::wstring_view line = lineAt(i);
            const std::size_t level = sectionLevel(line);
            if (level == 0)
                continue;
            const std::wstring_view title = trimmed(line.substr(level));
            std::wstring name = slug(title);
            if (anchor && name != *anchor)
                continue;
            const std::size_t closing = endLevel == 0 ? level : std::min(level, endLevel);
            std::size_t end = i + 1;
            for (; end < count; ++end)
            {
                const std::size_t inner = headingLevel(lineAt(end));
                if (inner != 0 && inner <= closing)
                    break;
            }
            return SectionRange{
                .heading = i,
                .end = end,
                .level = level,
                .title = std::wstring{ title },
                .anchor = std::move(name)
            };
        }
        return std::nullopt;
    }

    Notes::Notes(std::filesystem::path folder)
        :
        m_folder{ std::move(folder) }
    {
    }

    const Note* Notes::findNote(const std::wstring_view stem)
    {
        auto [entry, inserted] = m_notesByStem.try_emplace(std::wstring{ stem });
        CachedNote& slot = entry->second;
        if (!inserted)
            return slot.note ? &*slot.note : nullptr;
        const std::filesystem::path file =
            m_folder / (std::wstring{ stem } + std::wstring{ k_noteExtension });
        const std::optional<std::wstring> text = Documents::readTextFile(file,
            Documents::TextFileFallback::None, slot.error);
        if (!text)
            return nullptr;
        slot.note = parseNote(stem, *text);
        return &*slot.note;
    }

    const NoteSection* Notes::findSection(const std::wstring_view stem,
        const std::wstring_view anchor)
    {
        std::error_code error;
        return findSection(stem, anchor, error);
    }

    const NoteSection* Notes::findSection(const std::wstring_view stem,
        const std::wstring_view anchor, std::error_code& error)
    {
        error.clear();
        const Note* found = findNote(stem);
        if (!found)
        {
            error = m_notesByStem.at(std::wstring{ stem }).error;
            return nullptr;
        }
        for (const NoteSection& section : found->sections)
        {
            if (section.anchor == anchor)
                return &section;
        }
        return nullptr;
    }

    bool Notes::hasReadableNote(const std::wstring_view stem)
    {
        return findNote(stem) != nullptr;
    }

    bool Notes::hasSection(const std::wstring_view stem, const std::wstring_view anchor)
    {
        return findSection(stem, anchor) != nullptr;
    }

    const Stems& Notes::stems()
    {
        if (m_cachedStems)
            return *m_cachedStems;
        m_cachedStems.emplace();
        std::error_code error;
        for (const std::filesystem::directory_entry& entry :
            std::filesystem::directory_iterator{ m_folder, error })
        {
            if (!entry.is_regular_file(error) || entry.path().extension() != k_noteExtension)
                continue;
            const std::wstring stem = entry.path().stem().wstring();
            if (stem != k_readMeStem)
                m_cachedStems->push_back(stem);
        }
        std::ranges::sort(*m_cachedStems);
        return *m_cachedStems;
    }

    NoteHits Notes::findSectionsByAnchor(const std::wstring_view anchor)
    {
        NoteHits result;
        for (const std::wstring& stem : stems())
        {
            const Note* found = findNote(stem);
            if (!found)
                continue;
            for (const NoteSection& section : found->sections)
            {
                if (section.anchor == anchor)
                    result.push_back({ .note = found, .section = &section });
            }
        }
        return result;
    }

    void Notes::invalidateNote(const std::wstring_view stem)
    {
        m_notesByStem.erase(std::wstring{ stem });
        m_cachedStems.reset();
    }

    void Notes::clearCache()
    {
        m_notesByStem.clear();
        m_cachedStems.reset();
    }

    // Every heading under the title opens a section; a section's lines run to the next heading
    // that is not nested under it, so a ## section carries its ### subsections, heading lines
    // included. The title opens none, as it would carry the whole note.
    Note Notes::parseNote(const std::wstring_view stem, const std::wstring& text)
    {
        Note note{ .stem = std::wstring{ stem } };
        const Lines lines = splitLines(text);
        const auto lineAt = [&lines](std::size_t i) -> std::wstring_view {
            return lines[i];
        };
        std::size_t start = 0;
        while (std::optional<SectionRange> range = nextSection(start, lines.size(), lineAt))
        {
            start = range->heading + 1;
            NoteSection section{
                .heading = std::move(range->title),
                .anchor = std::move(range->anchor),
                .level = range->level
            };
            for (std::size_t i = start; i < range->end; ++i)
                section.lines.push_back(lines[i]);
            trimBlankLines(section.lines);
            note.sections.push_back(std::move(section));
        }
        return note;
    }
}
