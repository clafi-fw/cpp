export module SeeDocs_App.Notes;

import ClaFi.StdLib;

// **The footnotes**, each read on the first ask and cut into its sections. A section is a heading
// under the note's # title and the lines under it, up to the next heading of its own level or a
// higher one, and a reference reaches it by the slug of its heading. See the README beside the
// project.
namespace SeeDocs_App
{
    export using Lines = std::vector<std::wstring>;
    export using Stems = std::vector<std::wstring>;
    export inline constexpr std::wstring_view k_codeFence = L"    ";
    export inline constexpr std::wstring_view k_bulletMark = L"- ";
    export inline constexpr std::wstring_view k_bulletFollow = L"  ";
    export [[nodiscard]] bool isCodeLine(std::wstring_view line);
    export [[nodiscard]] bool isBulletLine(std::wstring_view line);
    export [[nodiscard]] std::wstring joinedLines(const Lines& lines);
    export void trimBlankLines(Lines&);

    export enum class NoteBlockKind
    {
        Blank,
        Heading,
        Code,
        Bullet,
        Paragraph
    };

    // The lines [first, end) as one editable line, with their markup.
    export struct NoteBlock
    {
        NoteBlockKind kind{ NoteBlockKind::Blank };
        std::wstring flowed;
        std::size_t first{};
        std::size_t end{};
    };

    export using NoteBlocks = std::vector<NoteBlock>;

    export [[nodiscard]] NoteBlocks noteBlocks(const Lines& lines);

    // One heading of a note and the lines under it.
    export struct NoteSection
    {
        std::wstring heading;    // as written, the # marks taken off
        std::wstring anchor;     // the heading's slug, which a reference names
        std::size_t level{ 0 };  // how many # marks the heading carries
        Lines lines;             // up to the next heading of this level or a higher one
    };

    export using NoteSections = std::vector<NoteSection>;

    // A note: its stem, and its sections in the order they are written.
    export struct Note
    {
        std::wstring stem;
        NoteSections sections;
    };

    // A section found by its anchor, and the note it stands in.
    export struct NoteHit
    {
        const Note* note{ nullptr };
        const NoteSection* section{ nullptr };
    };

    export using NoteHits = std::vector<NoteHit>;

    // The note the footnotes of declarations at the root of the sources go into.
    export constexpr std::wstring_view k_rootNote = L"Home";

    // The heading a footnote found by name is written under: the declaration's name, after its
    // owner's for a member - Button onClick - so that one heading reaches one declaration.
    export [[nodiscard]] std::wstring footnoteHeading(std::wstring_view owner,
        std::wstring_view name);
    // How many marks a heading line opens with; none for a line that is no heading.
    export [[nodiscard]] std::size_t headingLevel(std::wstring_view line);
    // The level of a heading that opens a section; none for the note's title or a plain line.
    export [[nodiscard]] std::size_t sectionLevel(std::wstring_view line);

    export struct SectionRange
    {
        std::size_t heading{};
        std::size_t end{};
        std::size_t level{};
        std::wstring title;
        std::wstring anchor;
    };

    // The first section at or after start, optionally restricted to one anchor.
    export [[nodiscard]] std::optional<SectionRange> nextSection(std::size_t start,
        std::size_t count, const std::function<std::wstring_view(std::size_t)>& lineAt,
        std::optional<std::wstring_view> anchor = std::nullopt, std::size_t endLevel = 0);

    // The folder of notes. A note is read once, on the first ask for it.
    export class Notes
    {
    public:
        explicit Notes(std::filesystem::path folder);
        Notes(const Notes&) = delete;
        Notes& operator=(const Notes&) = delete;
    public:
        [[nodiscard]] const std::filesystem::path& folder() const { return m_folder; }
        // The note of that stem, or null where the folder holds no such file.
        [[nodiscard]] const Note* note(std::wstring_view stem);
        // The section a reference reaches, or null where the note or the anchor is missing.
        [[nodiscard]] const NoteSection* section(std::wstring_view stem, std::wstring_view anchor);
        [[nodiscard]] const NoteSection* section(std::wstring_view stem, std::wstring_view anchor,
            std::error_code&);
        [[nodiscard]] bool exists(std::wstring_view stem);
        [[nodiscard]] bool reaches(std::wstring_view stem, std::wstring_view anchor);
        // The stems of every note in the folder, in name order.
        [[nodiscard]] const Stems& stems();
        // Every section of every note whose anchor is the one named, in the folder's order.
        [[nodiscard]] NoteHits sectionsNamed(std::wstring_view anchor);
        // Lets go of what was read of the note, so the next ask reads the file again. What was
        // handed out of it before goes with it.
        void forget(std::wstring_view stem);
        void forgetAll();   // every note, the same way
    private:
        [[nodiscard]] static Note read(std::wstring_view stem, const std::wstring& text);
    private:
        std::filesystem::path m_folder;
        struct ReadNote
        {
            std::optional<Note> note;
            std::error_code error;
        };
        std::map<std::wstring, ReadNote> m_read;
        std::optional<Stems> m_stems;
    };
}
