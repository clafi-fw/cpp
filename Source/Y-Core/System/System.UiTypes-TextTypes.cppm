export module ClaFi.Core.System.UiTypes :TextTypes;

import :Color;

import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi{

    // Which side of the theme something is drawn on. See UI-Types
    export enum class ColorMode
    {
        Dark,
        Light
    };

    // The mode the application is drawn in, as the user chose it. See UI-Types
    export enum class ColorModeSetting
    {
        Auto,
        Dark,
        Light
    };

    // Which of the theme's semantic hues an ink is drawn from. See UI-Types
    export enum class Pigment : std::size_t
    {
        First = 0,
        Yellow = 0,
        Green,
        Blue,
        Red,
        Purple,
        Orange,
        Count
    };

    export constexpr std::size_t k_pigmentsCount = static_cast<std::size_t>(Pigment::Count);

    // How colorful a color is and where it sits. See UI-Types
    export struct InkTone
    {
        float saturation{ 1.0f };
        float lightness{ 0.5f };
        bool operator==(const InkTone&) const = default;
    };

    // One color stated once for each side of the theme. See UI-Types
    export struct PigmentTones
    {
        InkTone dark{};
        InkTone light{};
    };

    // A shade of the ink, as a share of the gap between the surface and the ink. See UI-Types
    export enum class InkGrade : std::size_t
    {
        First = 0,
        Faint = 0,
        Subtle,
        Muted,
        Strong,
        Strongest,
        Count
    };

    export constexpr std::size_t k_inkGradesCount = static_cast<std::size_t>(InkGrade::Count);

    // The named steps' shares, as a dark surface reads them.
    export constexpr std::array<float, k_inkGradesCount> k_inkGrades{
        0.12f,
        0.27f,
        0.60f,
        0.80f,
        1.00f
    };

    // The share one of the named steps stands at. A grade is a share of the gap between the
    // surface and the ink, not a place on the lightness axis: elevationOf names the second.
    export [[nodiscard]] constexpr float gradeOf(InkGrade value) { return k_inkGrades[static_cast<std::size_t>(value)]; }

    // A share as a light surface reads it: the steps counted from the ink.
    export [[nodiscard]] constexpr float lightGradeOf(float grade, float lightnessFloor)
    {
        if (grade <= 0.0f || grade >= 1.0f)
            return grade;

        // The steps with the surface's end before them - the last step is the ink's end.
        std::array<float, k_inkGradesCount + 1> ladder{};
        for (std::size_t index = 0; index != k_inkGradesCount; ++index)
            ladder[index + 1] = k_inkGrades[index];

        // The segment the share falls in, and the same segment counted from the ink's end - every
        // step but the ink itself stopped short of it by the floor.
        const std::size_t last = k_inkGradesCount;
        const float reach = 1.0f - lightnessFloor;
        std::size_t index = 1;
        while (grade > ladder[index])
            ++index;
        const float from = (1.0f - ladder[last - index + 1]) * reach;
        const float to = index == last ? 1.0f : (1.0f - ladder[last - index]) * reach;
        const float along = (grade - ladder[index - 1]) / (ladder[index] - ladder[index - 1]);
        return from + (to - from) * along;
    }

    // How an ink's grade becomes a color. See UI-Types
    export enum class InkColor : std::size_t
    {
        Text,   // a shade of the ink the paint chain arrived at. See UI-Types
        Accent, // the hue the theme's own live states are drawn from. See UI-Types
        Spot,   // the second accent, for what stands apart from the interface. See UI-Types
        Yellow, // the yellow pigment. See UI-Types#yellow-green-blue-red-purple-orange
        Green,  // the green pigment. See UI-Types#yellow-green-blue-red-purple-orange
        Blue,   // the blue pigment. See UI-Types#yellow-green-blue-red-purple-orange
        Red,    // the red pigment. See UI-Types#yellow-green-blue-red-purple-orange
        Purple, // the purple pigment. See UI-Types#yellow-green-blue-red-purple-orange
        Orange, // the orange pigment. See UI-Types#yellow-green-blue-red-purple-orange
        Black,  // pure black, the same on either side of the theme. See UI-Types#black-white
        White,  // pure white, the same on either side of the theme. See UI-Types#black-white
        Count
    };

    // The pigment one of the semantic colors is drawn from, and none for the others.
    export [[nodiscard]] constexpr std::optional<Pigment> pigmentOf(InkColor color)
    {
        switch (color)
        {
            case InkColor::Yellow:
                return Pigment::Yellow;
            case InkColor::Green:
                return Pigment::Green;
            case InkColor::Blue:
                return Pigment::Blue;
            case InkColor::Red:
                return Pigment::Red;
            case InkColor::Purple:
                return Pigment::Purple;
            case InkColor::Orange:
                return Pigment::Orange;
            case InkColor::Text:
            case InkColor::Accent:
            case InkColor::Spot:
            case InkColor::Black:
            case InkColor::White:
            case InkColor::Count:
                break;
        }
        return std::nullopt;
    }

    // A color named rather than stated. See UI-Types
    export struct Ink
    {
    public:
        constexpr Ink() = default;
        bool operator==(const Ink&) const = default;
        InkColor color{ InkColor::Text };
        // The share of the gap between the surface and the ink, as a dark surface reads it.
        float grade{ gradeOf(InkGrade::Strongest) };
    };

    export using ColorDef = std::variant<Ink, Color>;

    // A run of a text, by where it starts and how long it is - unplaced while start is k_maxSize.
    export struct TextRange
    {
    public:
        std::size_t start{ k_maxSize };
        std::size_t length{ 0 };
    public:
        void reset();
        [[nodiscard]] constexpr bool hasText() const;
        // The last position the run covers, which a run of no length does not have.
        [[nodiscard]] std::size_t last() const { return start + length - 1; }
        [[nodiscard]] constexpr std::size_t end() const { return start + length; }
        [[nodiscard]] constexpr TextRange clampedTo(std::size_t size) const;
        // Borrows the range from text. Clamp it first if its start can lie past the end.
        [[nodiscard]] constexpr std::wstring_view viewOf(std::wstring_view text) const;
        [[nodiscard]] constexpr bool contains(std::size_t index) const;
        [[nodiscard]] TextRange overlap(const TextRange& other) const;   // what both ranges cover
        [[nodiscard]] constexpr TextRange covering(const TextRange& other) const;
        bool operator==(const TextRange&) const = default;
    };

    constexpr bool TextRange::hasText() const
    {
        return start != k_maxSize && length != 0;
    }

    constexpr std::wstring_view TextRange::viewOf(const std::wstring_view text) const
    {
        return text.substr(start, length);
    }

    constexpr TextRange TextRange::covering(const TextRange& other) const
    {
        if (start == k_maxSize)
            return other;
        if (other.start == k_maxSize)
            return *this;
        const std::size_t first = std::min(start, other.start);
        return { first, std::max(end(), other.end()) - first };
    }

    constexpr TextRange TextRange::clampedTo(const std::size_t size) const
    {
        const std::size_t first = std::min(start, size);
        return { first, std::min(length, size - first) };
    }

    constexpr bool TextRange::contains(const std::size_t index) const
    {
        return index >= start && index - start < length;
    }

    // Zero-based paragraph indices. A fold keeps its opening paragraph visible.
    export struct FoldBlock
    {
        std::size_t openingLineIndex{ 0 };
        std::size_t closingLineIndex{ 0 };
        TextRange openingTag{};     // within the opening line, part of the hover target
        std::wstring closingTag{};   // shown after the ellipsis when folded
        bool keepClosingLine{ false };
        [[nodiscard]] TextRange hiddenLines() const
        {
            return { openingLineIndex + 1,
                closingLineIndex - openingLineIndex - (keepClosingLine ? 1 : 0) };
        }
        bool operator==(const FoldBlock&) const = default;
    };

    export using FoldBlocks = std::vector<FoldBlock>;

    // What one edit did, in the coordinates of the text before it. See TextEngine-Types
    export struct TextEdit
    {
        TextRange replacedRange;
        std::size_t insertedLength{ 0 };

        [[nodiscard]] constexpr std::ptrdiff_t delta() const;
        static TextEdit merged(const TextEdit& first, const TextEdit& second);
    };

    // How far apart the tab stops of a paragraph stand, in spaces of the font it starts in - so in
    // a monospace font a tab reaches the next multiple of this many columns.
    export constexpr float k_tabStopSpaces = 4.0f;

    // The next tab column. A zero width leaves the column unchanged.
    export [[nodiscard]] constexpr std::size_t nextTabStop(const std::size_t column,
        const std::size_t width = static_cast<std::size_t>(k_tabStopSpaces))
    {
        return width == 0 ? column : (column / width + 1) * width;
    }

    // The column after a slice of text, with tabs advancing to the next stop.
    export [[nodiscard]] constexpr std::size_t columnAfter(std::wstring_view text,
        std::size_t column, const std::size_t tabWidth = static_cast<std::size_t>(k_tabStopSpaces))
    {
        while (!text.empty())
        {
            const std::size_t tab = text.find(L'\t');
            if (tab == text.npos)
                return column + text.size();
            column = nextTabStop(column + tab, tabWidth);
            text.remove_prefix(tab + 1);
        }
        return column;
    }
}

// =========================================================================
// **Implementations**
// =========================================================================

namespace ClaFi
{
    void TextRange::reset()
    {
        start = k_maxSize;
        length = 0;
    }

    // Unplaced where the two do not meet.
    TextRange TextRange::overlap(const TextRange& other) const
    {
        const std::size_t from = std::max(start, other.start);
        const std::size_t to = std::min(end(), other.end());
        if (from >= to)
            return {};
        return { from, to - from };
    }

    constexpr std::ptrdiff_t TextEdit::delta() const
    {
        return static_cast<std::ptrdiff_t>(insertedLength) - static_cast<std::ptrdiff_t>(replacedRange.length);
    }

    TextEdit TextEdit::merged(const TextEdit& first, const TextEdit& second)
    {
        // Two edits as one, the second stated in the coordinates the first left behind and the answer
        // in the coordinates before either. Key repeat outruns the paint loop, so several edits reach
        // the text before anything asks the layout about it, and one record has to carry all of them.
        //
        // The answer is the **hull** of the two, which can name text neither of them touched - a
        // position inside what the first edit inserted has no place in the coordinates before it, and
        // the edge of what that edit replaced stands for it. Widening is the safe direction: a hull too
        // wide re-shapes a paragraph that did not have to move, or is refused for crossing a boundary,
        // and both of those are answers the caller already handles.

        const std::size_t firstEnd = first.replacedRange.end();
        const std::ptrdiff_t firstDelta = first.delta();

        // A position in the text the first edit left behind, carried back to where it stood before
        // that edit. What the first edit inserted has no such place, so the far edge of what it
        // replaced stands for anything inside it.
        auto toBefore = [&](std::size_t position) {
            if (position <= first.replacedRange.start)
                return position;
            if (position >= first.replacedRange.start + first.insertedLength)
                return static_cast<std::size_t>(static_cast<std::ptrdiff_t>(position) - firstDelta);

            return firstEnd;
            };

        const std::size_t start = std::min(first.replacedRange.start, toBefore(second.replacedRange.start));
        const std::size_t end = std::max(firstEnd,
            toBefore(second.replacedRange.end()));

        const std::ptrdiff_t secondDelta = second.delta();

        // What the two did to the length is what the one has to do to it, whatever the hull came
        // to - which is the property the caller checks the record against.
        return {
            .replacedRange = {.start = start, .length = end - start },
            .insertedLength = static_cast<std::size_t>(
                static_cast<std::ptrdiff_t>(end - start) + firstDelta + secondDelta),
        };
    }
}
