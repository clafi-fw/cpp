module ClaFi.Core.TextEngine.History;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.StepHistory;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    // Whether a run that has just produced `previous` ends before `next`. A run is one word,
    // and the break is where a whitespace character meets one that is not, taken in the order
    // the two were typed or removed. One statement of the rule, read by typing and by both
    // delete keys - a backspace run reads its characters in the order the key took them out.
    bool endsRun(wchar_t previous, wchar_t next)
    {
        const bool previousIsSpace = std::iswspace(previous) != 0;
        const bool nextIsSpace = std::iswspace(next) != 0;
        return previousIsSpace != nextIsSpace;
    }

    std::wstring countedText(const std::size_t count, const std::wstring_view one,
        const std::wstring_view many)
    {
        if (count == 1)
            return std::wstring{ one };
        return std::to_wstring(count).append(L" ").append(many);
    }

    // Blanks draw nothing, so a name says what they are and how many.
    std::wstring blanksText(const std::wstring_view text)
    {
        const std::size_t breaks = static_cast<std::size_t>(std::ranges::count(text, L'\n'));
        if (breaks != 0)
            return countedText(breaks, L"line break", L"line breaks");
        const std::size_t tabs = static_cast<std::size_t>(std::ranges::count(text, L'\t'));
        if (tabs == text.size())
            return countedText(tabs, L"tab", L"tabs");
        if (tabs == 0)
            return countedText(text.size(), L"space", L"spaces");
        return countedText(text.size(), L"blank", L"blanks");
    }

    // A step has a one-line caption. The menu sets its width.
    std::wstring quotedText(const std::wstring_view text)
    {
        const auto isBlank = [](const wchar_t character) {
            return std::iswspace(character) != 0;
        };
        const auto first = std::ranges::find_if_not(text, isBlank);
        if (first == text.end())
            return blanksText(text);

        const auto last = std::ranges::find_if_not(text | std::views::reverse, isBlank).base();
        std::wstring result{ first, last };
        std::ranges::replace(result, L'\n', L' ');
        return result;
    }

    // TextHistory

    EditSelection TextHistory::replaceText(ControlText& text, EditKind kind, const TextRange& range,
        const Text& inserted, const Text& stepName, const EditSelection& before,
        const std::optional<EditSelection>& after)
    {
        if (!matchesExpectedTextLength(text))
            clear();

        // Both calls below clamp the range against the text, so this is the position the edit
        // actually happened at rather than the one it was asked for at.
        const std::size_t start = range.clampedTo(text.plainText().size()).start;
        Text removed = text.restorableText(range);
        // A paragraph an edit empties takes the look of what goes in, and undo puts its own back.
        const ParagraphLook lookBefore = text.paragraphLookAt(start);
        if (kind == EditKind::Restore)
            text.restoreText(range, inserted, inserted.paragraphLookAt(0));
        else
            text.replaceText(range, inserted);
        m_expectedTextLength = text.plainText().size();
        const std::optional<ParagraphLook> replacedLook = text.paragraphLookAt(start) != lookBefore
            ? std::optional<ParagraphLook>{ lookBefore }
            : std::nullopt;

        // **An automatic edit is part of the step that caused it**, and lands where it says: the
        // indent a line break brings, the block a paste is moved to. The step is closed to its
        // run from here, since undo takes its changes back in the reverse of the order they were
        // made, and a run growing past them would break that order.
        if (kind == EditKind::Automatic && m_canAppendAutomaticEdit)
        {
            Record& record = *m_records.newestStep();
            const std::size_t end = start + inserted.plainText().size();
            record.automaticChanges.push_back(Change{
                .start = start,
                .removed = std::move(removed),
                .inserted = inserted,
                .startParagraphLook = replacedLook,
            });
            record.after = after.value_or(EditSelection{
                .range = { end, 0 },
                .caretOnLeft = record.before.caretOnLeft,
                .affinityTrailing = record.before.affinityTrailing,
            });
            m_records.closeRun();
            return record.after.value();
        }

        Record* open = m_records.openStep();
        if (open && !after.has_value() && canMergeWithRun(*open, kind, start, removed, inserted))
        {
            mergeIntoRun(*open, start, removed, inserted);
            return selectionAfterEdit(*open);
        }

        // A step that replaced a selection is a boundary the user drew, and one that states where
        // it lands is a step of its own, so nothing joins either.
        const bool opensRun = !after.has_value() && (kind == EditKind::Typing
            || kind == EditKind::DeletingBack || kind == EditKind::DeletingForward);
        m_records.push(Record{
            .kind = kind,
            .change = Change{
                .start = start,
                .removed = std::move(removed),
                .inserted = inserted,
                .startParagraphLook = replacedLook,
            },
            .stepName = stepName,
            .before = before,
            .after = after,
        }, opensRun);
        m_canAppendAutomaticEdit = true;
        return selectionAfterEdit(*m_records.newestStep());
    }

    bool TextHistory::applyFormatting(ControlText& text, const TextLayer& change,
        const Text& stepName, const EditSelection& selection)
    {
        const TextRange range = selection.range.clampedTo(text.plainText().size());
        Text removed = text.restorableText(range);
        if (!text.formatRange(range, change))
            return false;
        if (!matchesExpectedTextLength(text))
            clear();
        m_expectedTextLength = text.plainText().size();
        m_records.push(Record{
            .kind = EditKind::Replace,
            .formattingOnly = true,
            .change = Change{
                .start = range.start,
                .removed = std::move(removed),
                .inserted = text.restorableText(range),
            },
            .stepName = stepName,
            .before = selection,
            .after = selection,
        }, false);
        m_canAppendAutomaticEdit = false;
        return true;
    }

    void TextHistory::recordSelectionChange(const Text& text, const Text& stepName,
        const EditSelection& before, const EditSelection& after)
    {
        if (!matchesExpectedTextLength(text))
        {
            clear();
        }
        m_expectedTextLength = text.plainText().size();
        m_records.push(Record{ .stepName = stepName, .before = before, .after = after }, false);
        m_canAppendAutomaticEdit = false;
    }

    std::optional<EditSelection> TextHistory::undo(ControlText& text, const std::size_t steps)
    {
        endEditRun();
        m_lastUndoRedoReplacedText = false;
        if (!matchesExpectedTextLength(text))
            clear();
        if (steps == 0 || steps > undoDepth())
            return {};

        const EditSelection result = m_records.undoStep(steps - 1).before;
        for (std::size_t i = 0; i != steps; ++i)
        {
            Record& record = *m_records.newestStep();
            m_lastUndoRedoReplacedText |= record.replacesText();
            revert(text, record);
            m_records.back(1);
        }
        m_expectedTextLength = text.plainText().size();
        return result;
    }

    std::optional<EditSelection> TextHistory::redo(ControlText& text, const std::size_t steps)
    {
        endEditRun();
        m_lastUndoRedoReplacedText = false;
        if (!matchesExpectedTextLength(text))
            clear();
        if (steps == 0 || steps > redoDepth())
            return {};

        for (std::size_t i = 0; i != steps; ++i)
        {
            const Record& record = m_records.redoStep(i);
            m_lastUndoRedoReplacedText |= record.replacesText();
            reapply(text, record);
        }
        const EditSelection result = selectionAfterEdit(m_records.redoStep(steps - 1));
        m_records.forward(steps);
        m_expectedTextLength = text.plainText().size();
        return result;
    }

    void TextHistory::writeUndoStep(const std::size_t i, Text& text) const
    {
        appendStepName(m_records.undoStep(i), text);
    }

    void TextHistory::writeRedoStep(const std::size_t i, Text& text) const
    {
        appendStepName(m_records.redoStep(i), text);
    }

    void TextHistory::endEditRun()
    {
        m_records.closeRun();
        m_canAppendAutomaticEdit = false;
    }

    void TextHistory::clear()
    {
        m_records.clear();
        m_lastUndoRedoReplacedText = false;
        m_canAppendAutomaticEdit = false;
        m_expectedTextLength = 0;
    }

    EditSelection TextHistory::selectionAfterEdit(const Record& record)
    {
        if (record.after.has_value())
            return record.after.value();
        const Change& change = record.change.value();
        const std::size_t caretPos = change.start + change.inserted.plainText().size();
        return {
            .range = { caretPos, 0 },
            .caretOnLeft = record.before.caretOnLeft,
            .affinityTrailing = record.before.affinityTrailing,
        };
    }

    bool TextHistory::canMergeWithRun(const Record& last, const EditKind kind,
        const std::size_t start, const Text& removed, const Text& inserted)
    {
        if (kind != last.kind || !last.change)
            return false;

        const std::wstring& newRemoved = removed.plainText();
        const std::wstring& newInserted = inserted.plainText();
        const std::wstring& runRemoved = last.change->removed.plainText();
        const std::wstring& runInserted = last.change->inserted.plainText();

        switch (kind)
        {
        case EditKind::Typing:
            // The character went in where the run left off, and took nothing out on the way:
            // a selection written over is a boundary of the user's own.
            if (!newRemoved.empty() || newInserted.empty() || runInserted.empty())
                return false;
            if (start != last.change->start + runInserted.size())
                return false;
            return !endsRun(runInserted.back(), newInserted.front());

        case EditKind::DeletingBack:
            // The key eats towards the start of the text, so the run grows backwards and this
            // step ends exactly where the run so far begins.
            if (!newInserted.empty() || newRemoved.empty() || runRemoved.empty())
                return false;
            if (start + newRemoved.size() != last.change->start)
                return false;
            return !endsRun(runRemoved.front(), newRemoved.back());

        case EditKind::DeletingForward:
            // The key eats what follows the caret, and the caret stays where it is, so every
            // step of the run starts at the same position.
            if (!newInserted.empty() || newRemoved.empty() || runRemoved.empty())
                return false;
            if (start != last.change->start)
                return false;
            return !endsRun(runRemoved.back(), newRemoved.front());

        default:
            return false;
        }
    }

    void TextHistory::mergeIntoRun(Record& record, const std::size_t start, const Text& removed,
        const Text& inserted)
    {
        switch (record.kind)
        {
        case EditKind::Typing:
            record.change->inserted << inserted;
            break;

        case EditKind::DeletingBack:
            {
                // The run grows towards the start of the text: this step took out what sits
                // before everything the run has taken so far, so the change's start moves back
                // with it and what came out goes in front.
                Text merged = removed;
                merged << record.change->removed;
                record.change->removed = std::move(merged);
                record.change->start = start;
                break;
            }

        case EditKind::DeletingForward:
            record.change->removed << removed;
            break;

        default:
            noReach("A step that joins no run was merged into");
        }
    }

    void TextHistory::Change::revert(ControlText& text)
    {
        const TextRange range{ start, inserted.plainText().size() };
        // A typing run can acquire formatting from characters earlier in the same step.
        inserted = text.selectedText(range);
        text.restoreText(range, removed, startParagraphLook);
    }

    void TextHistory::Change::reapply(ControlText& text) const
    {
        const std::optional<ParagraphLook> look = startParagraphLook
            ? std::optional{ inserted.paragraphLookAt(0) } : std::nullopt;
        text.restoreText({ start, removed.plainText().size() }, inserted, look);
    }

    void TextHistory::revert(ControlText& text, Record& record)
    {
        if (!record.change)
        {
            return;
        }
        for (Change& change : record.automaticChanges | std::views::reverse)
        {
            change.revert(text);
        }
        record.change->revert(text);
    }

    void TextHistory::reapply(ControlText& text, const Record& record)
    {
        if (!record.change)
        {
            return;
        }
        record.change->reapply(text);
        for (const Change& automatic : record.automaticChanges)
        {
            automatic.reapply(text);
        }
    }

    void TextHistory::appendStepName(const Record& record, Text& text)
    {
        if (!record.stepName.empty())
        {
            text << record.stepName;
            return;
        }
        if (!record.change)
        {
            text << L"Change typing style";
            return;
        }
        if (record.formattingOnly)
        {
            text << L"Format text";
            return;
        }
        const bool typed = !record.change->inserted.empty();
        const Text& shown = typed ? record.change->inserted : record.change->removed;
        text << (typed ? L"Type " : L"Delete ");
        text << ColoredText{ InkWell::accentInk(), quotedText(shown.plainText()) };
    }

    bool TextHistory::matchesExpectedTextLength(const Text& text) const
    {
        // An empty history holds no position to be wrong about, so it is in step with any text.
        return m_records.empty() || text.plainText().size() == m_expectedTextLength;
    }
}
