module ClaFi.Controls.CodeBox;

import ClaFi.Controls.DropList;
import ClaFi.Controls.FoldingTextBox;
import ClaFi.Controls.TextBox;

import ClaFi.StdActions;

import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Lines;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        // The least room between a row's name and the kind printed at the end of its line.
        constexpr float k_kindGap = 12.0f;

        // A possible completion before sorting and duplicate removal.
        struct CompletionCandidate
        {
            CompletionScope scope;
            const Syntax::CompletionEntry* owner;   // Declaring class or title key, if any.
            std::wstring_view name;
            Syntax::CompletionKind kind;
            const Syntax::CompletionEntry* entry;
            const Syntax::Declaration* declaration;   // null for a name the text does not declare
        };

        // Within each scope, local declarations come first, deepest first. Sort names using
        // the language's case rules and break ties by the start of the declaration's scope.
        [[nodiscard]] bool completionCandidateLess(const Syntax::Language& language,
            const CompletionCandidate& left, const CompletionCandidate& right)
        {
            if (left.scope != right.scope)
                return left.scope < right.scope;
            const bool leftDeclared = left.declaration != nullptr;
            const bool rightDeclared = right.declaration != nullptr;
            if (leftDeclared != rightDeclared)
                return leftDeclared;
            if (leftDeclared && left.declaration->depth != right.declaration->depth)
                return left.declaration->depth > right.declaration->depth;
            if (Syntax::completionNameLess(language, left.name, right.name))
                return true;
            if (Syntax::completionNameLess(language, right.name, left.name))
                return false;
            return leftDeclared && left.declaration->scope.start < right.declaration->scope.start;
        }

        // Keep local declarations separate so each retains its scope.
        [[nodiscard]] bool isDuplicateCompletion(const Syntax::Language& language,
            const CompletionCandidate& left, const CompletionCandidate& right)
        {
            return left.scope == right.scope
                && left.owner == right.owner
                && !left.declaration
                && !right.declaration
                && Syntax::completionNamesEqual(language, left.name, right.name);
        }

        // Group adjacent members with the same name. Each other item forms its own group.
        [[nodiscard]] std::size_t memberNameGroupEnd(const Syntax::Language& language,
            const CompletionItems& items, const std::size_t at)
        {
            const CompletionItem& first = items[at];
            std::size_t end = at + 1;
            if (first.scope != CompletionScope::Member)
                return end;
            while (end != items.size()
                && items[end].scope == CompletionScope::Member
                && Syntax::completionNamesEqual(language, items[end].name, first.name))
                ++end;
            return end;
        }

        // Global items always qualify. Other items require a matching owner in the list.
        [[nodiscard]] std::optional<std::size_t> completionOwnerRank(const CompletionItem& item,
            const Syntax::CompletionClasses& owners)
        {
            if (item.scope == CompletionScope::Global)
                return std::size_t{ 0 };
            for (std::size_t rank = 0; rank != owners.size(); ++rank)
            {
                if (owners[rank] == item.owner)
                    return rank;
            }
            return std::nullopt;
        }

        [[nodiscard]] bool isExcludedName(const Syntax::Language& language,
            const Syntax::CompletionNames& excludedNames, const std::wstring_view name)
        {
            return std::ranges::any_of(excludedNames, [&](const std::wstring_view other){
                return Syntax::completionNamesEqual(language, other, name);
            });
        }
    }

    DetectLanguageEvent::DetectLanguageEvent(const CodeBox& box, const std::wstring_view wholeText)
        :
        EventOf<const CodeBox>{ box },
        text{ wholeText }
    {
    }

    // CompletionItem

    bool CompletionItem::inForceAt(const std::size_t pos) const
    {
        return !declaration || declaration->inForceAt(pos);
    }

    // ParameterTooltip

    void ParameterTooltip::setCall(const Syntax::CompletionEntry& entry,
        const Syntax::SignatureParameters& parameters, const std::size_t argumentIndex)
    {
        text().clear();
        if (parameters.nameRanges.empty())
        {
            text() << L"No parameters";
        }
        else
        {
            const std::wstring_view signature = entry.signature;
            Text code{};
            // A caret past the last parameter marks none, and the tooltip stands as it is.
            std::size_t at = parameters.openingBracketOffset;
            if (argumentIndex < parameters.nameRanges.size())
            {
                const TextRange& name = parameters.nameRanges[argumentIndex];
                code << signature.substr(at, name.start - at);
                code << BoldText{ name.viewOf(signature) };
                at = name.end();
            }
            code << signature.substr(at);
            text() << StyledText{ TextStyles::Code, code };
        }
        if (!entry.hint.empty())
            text() << L"\n" << ColoredText{ InkGrade::Muted, entry.hint };
        invalidateFormAlign();
    }

    ScaledSize ParameterTooltip::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        maxDimensions.x = std::min(maxDimensions.x, event.scaleF(Tooltip::k_lineWidth));
        return WithTextLayout<FormControlBase>::measureText(event, maxDimensions, text);
    }

    // CodeBox

    void CodeBox::setLanguage(const Syntax::Language& language)
    {
        m_language = language;
        m_detectLanguage = DetectLanguage::No;
        rebuildSyntaxState(text().plainText());
        invalidateFormAlign();
    }

    void CodeBox::setDetectLanguage(const DetectLanguage value)
    {
        m_detectLanguage = value;
        rebuildSyntaxState(text().plainText());
        invalidateFormAlign();
    }

    void CodeBox::setCompletion(const Syntax::CompletionEntries* entries)
    {
        m_completion = entries;
        m_completionItemsStale = true;
        hideCompletion();
        hideParameterTooltip();
    }

    void CodeBox::setTitleBlock(const Syntax::TitleBlock* block)
    {
        m_titleBlock = block;
        m_completionItemsStale = true;
        hideCompletion();
    }

    void CodeBox::showCompletion()
    {
        m_explicitCompletionRequested = true;
        requestCompletion(true);
    }

    void CodeBox::showParameterTooltip()
    {
        requestParameterTooltip(true);
    }

    void CodeBox::setIndentUnit(const Syntax::IndentUnit& value)
    {
        m_indentUnit = value;
        m_detectIndent = DetectIndent::No;
        m_detectedIndentUnit.reset();
    }

    void CodeBox::setDetectIndent(const DetectIndent value)
    {
        m_detectIndent = value;
        m_detectedIndentUnit.reset();
        if (value == DetectIndent::Yes)
            m_detectedIndentUnit = Syntax::detectIndentUnit(text().plainText());
    }

    void CodeBox::setIndentGuides(const IndentGuides value)
    {
        m_indentGuides = value;
        invalidate();
    }

    ScrollMetrics CodeBox::scrollMetrics() const
    {
        ScrollMetrics result = TextBox::scrollMetrics();
        result.allowScrollPastEnd = readOnly() == ReadOnly::No;
        return result;
    }

    Syntax::IndentUnit CodeBox::indentUnitInUse() const
    {
        return m_detectedIndentUnit.value_or(m_indentUnit);
    }

    void CodeBox::indentLines()
    {
        if (readOnly() == ReadOnly::Yes)
            return;
        shiftIndentation(false);
    }

    void CodeBox::outdentLines()
    {
        if (readOnly() == ReadOnly::Yes)
            return;
        shiftIndentation(true);
    }

    void CodeBox::reindentLines()
    {
        if (readOnly() == ReadOnly::Yes)
            return;
        ensureCaret();
        const TextRange selection = selectedRange();
        Syntax::IndentLines lines = sourceLines();
        // Nothing selected is the whole text.
        const auto [first, last] = selection.length ? lines.coveredLines(selection)
            : Syntax::LineInterval{ 0, lines.count() - 1 };
        applyIndentEdit(Syntax::reindentEdit(lines, first, last, indentUnitInUse(), selection,
            editProps()->caretOnLeft), EditKind::Replace,
            linesStepName(L"Reindent", last - first + 1));
    }

    void CodeBox::layoutTextChanged(const Text& text, const TextEdit* edit) const
    {
        m_declarationsStale = true;
        m_isSourceBlockCacheStale = true;
        if (!edit)
        {
            rebuildSyntaxState(text.plainText());
            return;
        }

        const std::size_t firstEditedLine = m_lineStates.lineAt(edit->replacedRange.start);
        const std::size_t lastEditedLine = m_lineStates.lineAt(edit->replacedRange.end());
        const std::size_t oldLineCount = m_lineStates.lineCount();
        m_lineStates.applyEdit(text.plainText(), *edit);
        const std::ptrdiff_t lineDelta = static_cast<std::ptrdiff_t>(m_lineStates.lineCount())
            - static_cast<std::ptrdiff_t>(oldLineCount);
        adjustFoldsForEdit(firstEditedLine, lastEditedLine, lineDelta);
    }

    void CodeBox::textEdited()
    {
        TextBox::textEdited();
        m_nextTabMovesFocus = false;
        // A list up is about the name as it stood before the edit. A row being taken is the one
        // edit it does not follow: the list has just come down for it.
        if (isCompletionListOpen() && !m_isApplyingCompletion)
            requestCompletion(false);
        // A tooltip up is about the call as it stood before the edit.
        if (isParameterTooltipVisible())
            requestParameterTooltip(false);
    }

    void CodeBox::caretMoved()
    {
        FoldingTextBox::caretMoved();
        m_nextTabMovesFocus = false;
        // The focus arriving or leaving is a caret move, and it changes what Reindent is about.
        Action::invalidateAll({ StdActions::reindent, StdActions::toggleComment });
        // The caret has left the name the list was about - a click, an arrow key, the focus going.
        hideCompletion();
        // The tooltip follows the caret through the call and comes down where it leaves it - and
        // where the focus leaves the box, whatever the caret stands in.
        if (!isFocused())
            hideParameterTooltip();
        else if (isParameterTooltipVisible())
            requestParameterTooltip(false);
    }

    void CodeBox::nestedKeyDown(KeyDownEvent& event)
    {
        // Every press settles whether its character belongs in the text before the character
        // arrives - see charPress.
        m_acceptNextChar = true;
        // Escape hands the key after it to the form, so a Tab right after one moves the focus on.
        // A modifier pressed on the way to that Tab is no key of its own.
        const bool modifierAlone = event.key == Keys::Shift || event.key == Keys::Ctrl
            || event.key == Keys::Alt;
        const bool tabMovesFocus = modifierAlone
            ? m_nextTabMovesFocus : std::exchange(m_nextTabMovesFocus, false);
        const bool writable = readOnly() == ReadOnly::No;
        const bool shown = isCompletionListOpen();
        switch (event.key)
        {
        case Keys::Space:
            // Ctrl+Space is the list's and Ctrl+Shift+Space the tooltip's, only in a box that has
            // one: elsewhere each is a space.
            if (event.modifiers.ctrl && !event.modifiers.alt && writable)
            {
                const bool tooltip = event.modifiers.shift;
                const bool answered = tooltip
                    ? m_completion && m_lineStates.language().parameters
                    : m_completion || m_titleBlock;
                if (answered)
                {
                    event.handled = true;
                    m_acceptNextChar = false;
                    if (tooltip)
                        showParameterTooltip();
                    else
                        showCompletion();
                    return;
                }
            }
            break;

        case Keys::Return:
        case Keys::Tab:
            if (shown)
            {
                // Both keys take the completion and suppress the character that follows.
                m_acceptNextChar = false;
                if (event.key == Keys::Tab)
                    event.handled = m_completionList->pickHighlightedItem(event.modifiers, event.stamp);
                else
                    m_completionList->handleKeyDown(event);
                if (event.handled)
                    return;
                m_acceptNextChar = true;
            }
            // Tab indents in a box that can be typed into; with Ctrl or Alt held, or right after
            // Escape, it is the form's. See Controls#indents
            if (event.key == Keys::Tab && writable && !tabMovesFocus && !event.modifiers.ctrl
                && !event.modifiers.alt)
            {
                event.handled = true;
                if (event.modifiers.shift)
                    outdentLines();
                else
                    indentWithTab();
                return;
            }
            break;

        case Keys::Escape:
            // The list first, then the tooltip: each press takes one window down.
            if (shown || m_completionRequest.pending())
            {
                event.handled = true;
                hideCompletion();
                return;
            }
            if (isParameterTooltipVisible() || m_parameterTooltipRequest.pending())
            {
                event.handled = true;
                hideParameterTooltip();
                return;
            }
            m_nextTabMovesFocus = true;
            break;

        case Keys::BackSpace:
            if (writable && event.modifiers.empty() && unindentAtCaret())
            {
                event.handled = true;
                return;
            }
            break;

        case Keys::Up:
        case Keys::Down:
        case Keys::Prior:
        case Keys::Next:
            if (shown && event.modifiers.empty())
            {
                m_completionList->handleKeyDown(event);
                return;
            }
            break;
        }
        TextBox::nestedKeyDown(event);
    }

    void CodeBox::editModeCharPress(CharPressEvent& event)
    {
        if (!m_acceptNextChar)
        {
            m_acceptNextChar = true;
            return;
        }
        TextBox::editModeCharPress(event);
        if (readOnly() == ReadOnly::Yes)
            return;
        const wchar_t character = event.character();
        if (character == Keys::Return)
        {
            if (allowLineBreaks() == AllowLineBreaks::Yes)
                indentAfterBreak();
            return;
        }
        if (!std::iswprint(character))
            return;
        // A character that is no part of a name finishes the word before it, and a line's first
        // word finished is what places a closer.
        const bool names = Syntax::isNameChar(character, m_lineStates.language());
        if (!names)
            realignFinishedWord(true);
        // A name being typed, or a dot, is what lists names by itself - and the mark that opens a
        // title block's key, its equals sign and a comma. Asked after the edit, which is what the
        // list is about.
        const bool titleMark = m_titleBlock
            && (character == L'=' || character == L','
                || m_titleBlock->prefix.ends_with(character));
        if (names || character == L'.' || titleMark)
            requestCompletion(true);
        // A bracket opened is what shows a call's signature by itself.
        if (character == L'(' || character == L'[')
            requestParameterTooltip(true);
    }

    std::size_t CodeBox::rowHome(const CaretHit caretHit) const
    {
        const std::size_t rowStart = TextBox::rowHome(caretHit);
        const std::size_t line = m_lineStates.lineAt(rowStart);
        if (rowStart != m_lineStates.lineStart(line))
        {
            return rowStart;
        }
        const std::wstring_view lineText = m_lineStates.lineText(text().plainText(), line);
        const std::size_t caret = std::clamp(caretHit.pos, rowStart, rowStart + lineText.size());
        return rowStart + Syntax::homeIndex(lineText, caret - rowStart);
    }

    void CodeBox::textPasted(const TextRange& pasted)
    {
        Syntax::IndentLines lines = sourceLines();
        applyIndentEdit(Syntax::pasteEdit(lines, pasted, indentUnitInUse()), EditKind::Automatic);
    }

    void CodeBox::adjustContextPopup(AdjustContextPopupEvent& event)
    {
        if (readOnly() == ReadOnly::No)
        {
            event.actions.push_back(nullptr);
            event.actions.push_back(&StdActions::reindent);
            if (!lineCommentMarker().empty())
                event.actions.push_back(&StdActions::toggleComment);
        }
        TextBox::adjustContextPopup(event);
    }

    std::wstring_view CodeBox::foldingText() const
    {
        return text().plainText();
    }

    const FoldBlocks& CodeBox::foldBlocks() const
    {
        if (m_isSourceBlockCacheStale)
        {
            const Syntax::IndentLines lines{ m_lineStates, foldingText() };
            m_sourceBlocks = Syntax::sourceBlocks(m_lineStates.language(), lines,
                &m_parentBlocksByClosingLine);
            m_isSourceBlockCacheStale = false;
        }
        return m_sourceBlocks;
    }

    std::wstring CodeBox::foldClosingTag(const FoldBlock& block) const
    {
        return Syntax::foldClosingTag(block, m_parentBlocksByClosingLine);
    }

    void CodeBox::paintBehindText(PaintEvent& event, TextLayout& layout, const FloatPoint origin)
    {
        if (m_indentGuides == IndentGuides::No || foldBlocks().empty())
        {
            return;
        }
        const std::wstring_view plain = text().plainText();
        const Syntax::IndentLines lines{ m_lineStates, plain };

        // The lines in view, by where the viewport's top and bottom fall in the text.
        const FloatRect view = event.viewport();
        const std::size_t firstShown = layout.paragraphIndexAtY(view.top - origin.y);
        const std::size_t lastShown = layout.paragraphIndexAtY(view.bottom - origin.y);

        // The caret's block: of the blocks whose opener and closer lie either side of its line,
        // the last to open, since the blocks stand in the order they open.
        std::size_t caretBlock = m_sourceBlocks.size();
        const EditProps* edit = editProps();
        if (edit && edit->hasCaret())
        {
            const std::size_t caretLine = m_lineStates.lineAt(caretPos());
            for (std::size_t index = 0; index != m_sourceBlocks.size(); ++index)
            {
                const Syntax::SourceBlock& block = m_sourceBlocks[index];
                if (block.openingLineIndex < caretLine && caretLine < block.closingLineIndex)
                {
                    caretBlock = index;
                }
            }
        }

        // A guide is one device pixel wide, at the middle of its pixel column, which is where a
        // stroke that wide lands whole. The caret's block stands a grade over the rest.
        const Color guideInk = event.textRgb(InkGrade::Faint);
        const Color caretGuideInk = event.textRgb(InkGrade::Subtle);
        Graphics::Canvas& canvas = event.canvas();
        for (std::size_t index = 0; index != m_sourceBlocks.size(); ++index)
        {
            const Syntax::SourceBlock& block = m_sourceBlocks[index];
            if (block.closingLineIndex <= firstShown || block.openingLineIndex >= lastShown
                || isLineHidden(block.openingLineIndex) || isLineHidden(block.openingLineIndex + 1)
                || isLineHidden(block.closingLineIndex))
            {
                continue;
            }

            // At the opener line's first character, over the lines between the opener and the
            // closer that are blank or start right of it - not a middle word standing at the
            // block's own column, a private or an except.
            const std::wstring_view openerText = lines.text(block.openingLineIndex);
            const std::size_t column = Syntax::indentColumns(openerText);
            const CaretHit openerHit = {
                m_lineStates.lineStart(block.openingLineIndex)
                    + ClaFi::countLeadingBlanks(openerText),
                false,
            };
            const float x = std::floor(origin.x + layout.getCaretRect(openerHit).left) + 0.5f;
            const Color& ink = index == caretBlock ? caretGuideInk : guideInk;
            const auto crosses = [&](const std::size_t line){
                const std::wstring_view lineText = lines.text(line);
                return ClaFi::isBlankLine(lineText)
                    || Syntax::indentColumns(lineText) > column;
            };

            std::size_t line = std::max(block.openingLineIndex + 1, firstShown);
            const std::size_t end = std::min(block.closingLineIndex, lastShown + 1);
            while (line < end)
            {
                if (!crosses(line))
                {
                    ++line;
                    continue;
                }
                const std::size_t runFirst = line;
                while (line < end && crosses(line))
                {
                    ++line;
                }
                const std::size_t runLast = line - 1;
                const CaretHit firstHit = { m_lineStates.lineStart(runFirst), false };
                const CaretHit lastHit = { m_lineStates.lineStart(runLast), false };
                const FloatPoint top = {
                    x,
                    std::round(origin.y + layout.getCaretRect(firstHit).top),
                };
                const FloatPoint bottom = {
                    x,
                    std::round(origin.y + layout.getCaretRect(lastHit).bottom),
                };
                canvas.drawLine(top, bottom, ink, 1.0f);
            }
        }
    }

    void CodeBox::foldsChanged()
    {
        hideCompletion();
        hideParameterTooltip();
    }

    void CodeBox::rebuildSyntaxState(const std::wstring_view text) const
    {
        m_completionItemsStale = true;
        m_declarationsStale = true;
        m_isSourceBlockCacheStale = true;
        clearCollapsedBlocks();
        m_detectedIndentUnit.reset();
        if (m_detectIndent == DetectIndent::Yes)
            m_detectedIndentUnit = Syntax::detectIndentUnit(text);
        if (m_detectLanguage == DetectLanguage::No)
        {
            m_lineStates.reset(m_language, text);
            return;
        }

        DetectLanguageEvent event{ *this, text };
        emitEvent(event);
        m_lineStates.reset(event.language, text);
    }

    void CodeBox::paragraphColors(const std::size_t paragraph,
        const std::wstring_view paragraphText, std::vector<ColorSpan>& out) const
    {
        m_lineStates.tokensOf(paragraph, paragraphText, m_lineTokens);

        // A kind with no ink of its own is drawn in the text's, and states no span for it.
        const Ink textInk{};
        for (const Syntax::Token& token : m_lineTokens)
        {
            const Ink& ink = m_inks[token.kind];
            if (ink == textInk)
                continue;

            // Two tokens in one ink standing side by side are one span.
            if (!out.empty() && out.back().range.end() == token.range.start
                && out.back().value == ColorDef{ ink })
            {
                out.back().range.length += token.range.length;
                continue;
            }
            out.push_back({ token.range, ink });
        }
    }

    void CodeBox::PopupRequest::post(CodeBox& box, const bool opening, void (CodeBox::*update)(bool))
    {
        m_openRequested = m_openRequested || opening;
        m_layoutRequest.post(box.form(), [this, &box, update] {
            (box.*update)(std::exchange(m_openRequested, false));
        });
    }

    void CodeBox::PopupRequest::cancel()
    {
        m_layoutRequest.cancel();
        m_openRequested = false;
    }

    FloatRect CodeBox::popupAnchor(const std::size_t caret, const std::size_t start) const
    {
        FloatRect anchor = caretRectInForm(caret);
        anchor.left = caretRectInForm(start).left;
        return anchor;
    }

    bool CodeBox::isCompletionListOpen() const
    {
        // isActivePopupTarget() also returns true for the context menu.
        return m_completionList.has_value() && m_completionList->isOpen();
    }

    void CodeBox::requestCompletion(const bool opening)
    {
        // A box with nothing to complete from, or one nothing can be typed into, lists nothing.
        if ((!m_completion && !m_titleBlock) || readOnly() == ReadOnly::Yes)
            return;
        m_completionRequest.post(*this, opening, &CodeBox::updateCompletion);
    }

    void CodeBox::updateCompletion(const bool opening)
    {
        const bool explicitRequest = std::exchange(m_explicitCompletionRequested, false);
        if (!opening && !isCompletionListOpen())
            return;

        const CaretLine line = caretLine();
        // A title block's line lists its keys and values, typed or not. See Syntax#titleblock
        if (const std::optional<Syntax::TitleCompletionContext> title =
            titleCompletionContext(line))
        {
            const Syntax::CompletionClasses owners = { title->key ? &title->key->entry : nullptr };
            showFilteredCompletions(CompletionScope::Title, owners, title->excludedNames,
                line, title->wordStart);
            return;
        }
        if (!m_completion)
        {
            hideCompletion();
            return;
        }

        const Syntax::Language& language = m_lineStates.language();
        const Syntax::CompletionContext place =
            Syntax::completionContextAt(language, line.text, line.caretOffsetInLine);
        const std::wstring_view typedPrefix = place.typedPrefix(line.text);
        m_lineStates.tokensOf(line.lineIndex, line.text, m_lineTokens);
        // An explicit request or a member access allows an empty prefix. Comments and
        // strings still suppress completion.
        const bool canShowCompletions =
            (explicitRequest || place.isMemberAccess || !typedPrefix.empty())
            && !Syntax::completionBlocked(m_lineTokens, line.caretOffsetInLine);
        if (!canShowCompletions)
        {
            hideCompletion();
            return;
        }

        // The text's own names are read as the list opens, and again on demand; a list up keeps
        // its reading, since the keys that narrow it change no declaration it is about.
        if (!isCompletionListOpen() || explicitRequest)
            refreshDeclarationsIfNeeded();
        // After a dot, the members of the subject's classes - and no list where they are not
        // known. See Syntax#completionmemberclasses
        Syntax::CompletionClasses classes;
        if (place.isMemberAccess)
        {
            classes = Syntax::completionMemberClasses(language, *m_completion, m_declarations,
                Syntax::completionSubject(language, line.text, m_lineTokens, place),
                line.lineStartOffset + line.caretOffsetInLine);
            if (classes.empty())
            {
                hideCompletion();
                return;
            }
        }
        const CompletionScope scope = place.isMemberAccess
            ? CompletionScope::Member
            : CompletionScope::Global;
        showFilteredCompletions(scope, classes, {}, line, place.wordStart);
    }

    std::optional<Syntax::TitleCompletionContext> CodeBox::titleCompletionContext(
        const CaretLine& line) const
    {
        if (!m_titleBlock)
            return std::nullopt;
        return Syntax::titleCompletionContextAt(m_lineStates.language(), *m_titleBlock,
            sourceLines(), line.lineIndex, line.caretOffsetInLine);
    }

    void CodeBox::showFilteredCompletions(const CompletionScope scope,
        const Syntax::CompletionClasses& owners, const Syntax::CompletionNames& excludedNames,
        const CaretLine& line, const std::size_t wordStart)
    {
        const Syntax::Language& language = m_lineStates.language();
        ensureCompletionList();
        if (std::exchange(m_completionItemsStale, false))
            buildCompletionItems(language);
        const std::wstring_view typedPrefix = line.text.substr(wordStart,
            line.caretOffsetInLine - wordStart);
        filterCompletionItems(language, scope, owners, typedPrefix,
            line.lineStartOffset + line.caretOffsetInLine, excludedNames);
        if (m_filteredCompletionIndices.empty())
        {
            hideCompletion();
            return;
        }
        DropListItems listItems;
        listItems.reserve(m_filteredCompletionIndices.size());
        for (const std::size_t item : m_filteredCompletionIndices)
            listItems.push_back(completionListItem(m_completionItems[item], typedPrefix.size()));

        // Under the caret's line, from where the name starts, so the rows stand under the letters
        // they complete, the first current - an exact match, where there is one. In the form's
        // coordinates, which a popup's placement is stated in.
        const FloatRect anchor = popupAnchor(line.lineStartOffset + line.caretOffsetInLine,
            line.lineStartOffset + wordStart);
        m_completionList->show(std::move(listItems), 0, FormPlacement::BottomLeft, anchor);
        // The tooltip takes the side of the line the list has left - see updateParameterTooltip.
        if (isParameterTooltipVisible())
            requestParameterTooltip(false);
    }

    void CodeBox::buildCompletionItems(const Syntax::Language& language)
    {
        std::vector<CompletionCandidate> sources;
        for (const Syntax::Declaration& declaration : m_declarations)
        {
            sources.push_back({
                CompletionScope::Global, nullptr, declaration.entry.name, declaration.entry.kind,
                &declaration.entry, &declaration
            });
        }
        for (const std::wstring_view keyword : language.keywords)
        {
            sources.push_back({
                CompletionScope::Global, nullptr, keyword, Syntax::CompletionKind::Keyword,
                nullptr, nullptr
            });
        }
        if (m_completion)
        {
            for (const Syntax::CompletionEntry& entry : *m_completion)
            {
                sources.push_back({
                    CompletionScope::Global, nullptr, entry.name, entry.kind, &entry, nullptr
                });
                // A member keeps its class, which is what a dot shows it by. The parent's members
                // stand under the parent, so a class repeats none of them.
                for (const Syntax::CompletionEntry& method : entry.methods)
                {
                    sources.push_back({
                        CompletionScope::Member, &entry, method.name, method.kind, &method,
                        nullptr
                    });
                }
                for (const Syntax::CompletionEntry& property : entry.properties)
                {
                    sources.push_back({
                        CompletionScope::Member, &entry, property.name, property.kind, &property,
                        nullptr
                    });
                }
            }
        }
        if (m_titleBlock)
        {
            // A value keeps its key, the way a member keeps its class.
            for (const Syntax::TitleKey& key : m_titleBlock->keys)
            {
                sources.push_back({
                    CompletionScope::Title, nullptr, key.entry.name, key.entry.kind, &key.entry,
                    nullptr
                });
                for (const Syntax::CompletionEntry& value : key.values)
                {
                    sources.push_back({
                        CompletionScope::Title, &key.entry, value.name, value.kind, &value, nullptr
                    });
                }
            }
        }

        // Stable, so of an entry stated twice the first statement is the one kept.
        std::ranges::stable_sort(sources,
            [&](const CompletionCandidate& left, const CompletionCandidate& right) {
                return completionCandidateLess(language, left, right);
            });
        const auto duplicates = std::ranges::unique(sources,
            [&](const CompletionCandidate& left, const CompletionCandidate& right) {
                return isDuplicateCompletion(language, left, right);
            });
        sources.erase(duplicates.begin(), duplicates.end());

        m_completionItems.clear();
        m_completionItems.reserve(sources.size());
        for (const CompletionCandidate& source : sources)
        {
            m_completionItems.push_back({
                .scope = source.scope,
                .owner = source.owner,
                .name = std::wstring{ source.name },
                .kind = source.kind,
                .entry = source.entry,
                .declaration = source.declaration
            });
        }
    }

    void CodeBox::filterCompletionItems(const Syntax::Language& language,
        const CompletionScope scope, const Syntax::CompletionClasses& owners,
        const std::wstring_view typedPrefix, const std::size_t caret,
        const Syntax::CompletionNames& excludedNames)
    {
        m_filteredCompletionIndices.clear();
        const CompletionItems& items = m_completionItems;
        std::size_t at = 0;
        while (at != items.size())
        {
            // Keep the eligible item with the nearest owner in each group.
            const std::size_t end = memberNameGroupEnd(language, items, at);
            std::optional<std::size_t> pick{};
            std::size_t pickRank = 0;
            for (std::size_t i = at; i != end; ++i)
            {
                const CompletionItem& item = items[i];
                const std::optional<std::size_t> rank = completionOwnerRank(item, owners);
                const bool eligible = item.scope == scope
                    && item.inForceAt(caret)
                    && rank.has_value()
                    && !isExcludedName(language, excludedNames, item.name);
                if (eligible && (!pick.has_value() || *rank < pickRank))
                {
                    pick = i;
                    pickRank = *rank;
                }
            }
            if (pick.has_value()
                && Syntax::matchesCompletionPrefix(language, items[*pick].name, typedPrefix))
                m_filteredCompletionIndices.push_back(*pick);
            at = end;
        }
        std::ranges::stable_partition(m_filteredCompletionIndices, [&](const std::size_t item){
            return Syntax::completionNamesEqual(language, items[item].name, typedPrefix);
        });
    }

    // The part typed so far in the spot, the rest in the text's own ink, and the kind muted at
    // the end of the line - a flex space lands every kind on the list's right edge. The tooltip is
    // the signature in the code style and the sentence under it; a keyword, or an entry that says
    // no more than its name, has none.
    DropListItem CodeBox::completionListItem(const CompletionItem& item,
        const std::size_t typedPrefixLength)
    {
        DropListItem listItem{};
        const std::wstring_view name = item.name;
        listItem.text.appendMarked(name, TextRange{ 0, typedPrefixLength });
        listItem.text << FlexSpace{ k_kindGap };
        listItem.text << ColoredText{ InkGrade::Muted, Syntax::completionKindName(item.kind) };

        const Syntax::CompletionEntry* entry = item.entry;
        if (!entry || (entry->signature.empty() && entry->hint.empty()))
            return listItem;
        const std::wstring& signature = entry->signature.empty() ? entry->name : entry->signature;
        listItem.tooltip << StyledText{ TextStyles::Code, signature };
        if (!entry->hint.empty())
            listItem.tooltip << L"\n" << ColoredText{ InkGrade::Muted, entry->hint };
        return listItem;
    }

    void CodeBox::refreshDeclarationsIfNeeded()
    {
        if (!std::exchange(m_declarationsStale, false))
            return;
        const Syntax::DeclarationReader reader = m_lineStates.language().declarations;
        Syntax::Declarations read = reader ? reader(text().plainText()) : Syntax::Declarations{};
        if (read == m_declarations)
            return;
        m_declarations = std::move(read);
        m_completionItemsStale = true;
    }

    void CodeBox::hideCompletion()
    {
        // A request still pending would put the list back up after it was taken down.
        m_completionRequest.cancel();
        m_explicitCompletionRequested = false;
        // The tooltip beside the current row goes with the list - see DropList::hide.
        if (m_completionList.has_value())
            m_completionList->hide();
        // And the tooltip over the call comes back to its own side of the line - asked even of a
        // list already down, as one a click took a line from is. See DropList::pick
        if (isParameterTooltipVisible())
            requestParameterTooltip(false);
    }

    void CodeBox::ensureCompletionList()
    {
        if (m_completionList.has_value())
            return;
        // Ten rows and a bar past that, and a width of its own - the caret it stands under has
        // none to give it.
        m_completionList.emplace(*this, [this](const DropListPick& picked) {
            applyCompletion(m_completionItems[m_filteredCompletionIndices[picked.itemIndex]]);
        }, DropListOptions{
            .maxVisibleRows = k_maxVisibleCompletionRows,
            .minWidth = k_completionMinWidth
        });
        // A pass that sized the list again may have moved it to the other side of the line.
        m_completionList->setPlacementCallback([this]() {
            if (isParameterTooltipVisible())
                requestParameterTooltip(false);
        });
    }

    void CodeBox::applyCompletion(const CompletionItem& item)
    {
        const CaretLine line = caretLine();
        const bool title = item.scope == CompletionScope::Title;
        std::size_t wordStart = 0;
        std::wstring written{ item.name };
        bool valueFollows = false;
        if (title)
        {
            const std::optional<Syntax::TitleCompletionContext> place =
                titleCompletionContext(line);
            if (!place)
            {
                hideCompletion();
                return;
            }
            // A key is written with its equals sign where nothing follows the caret, and its
            // values are listed next; a value stands a blank off the sign or the comma before it.
            // See Controls#completionlist
            wordStart = place->wordStart;
            const bool lineEnds = Syntax::trimTitleValue(line.text.substr(place->caret)).empty();
            const wchar_t before = wordStart != 0 ? line.text[wordStart - 1] : L'\0';
            if (!place->key && lineEnds)
            {
                written += L" = ";
                valueFollows = true;
            }
            else if (place->key && (before == L'=' || before == L','))
            {
                written = L" " + written;
            }
        }
        else
        {
            const Syntax::CompletionContext place =
                Syntax::completionContextAt(m_lineStates.language(), line.text,
                    line.caretOffsetInLine);
            wordStart = place.wordStart;
        }
        hideCompletion();
        // One edit, undone as one: the name as typed goes, and the row's own spelling stands in
        // its place with the caret after it.
        Text stepName{};
        stepName << L"Complete " << ColoredText{ InkWell::accentInk(), item.name };
        {
            const ScopedPushPop<bool> applyingCompletion{ m_isApplyingCompletion, true };
            setSelection(line.lineStartOffset + wordStart,
                line.lineStartOffset + line.caretOffsetInLine);
            applyEdit(ensureCaret(), Text{ written }, EditKind::Replace, stepName);
        }
        if (valueFollows)
            requestCompletion(true);
        else if (!title)
            realignFinishedWord(false);
    }

    bool CodeBox::isParameterTooltipVisible() const
    {
        return m_parameterTooltip.has_value() && m_parameterTooltip->visible();
    }

    void CodeBox::requestParameterTooltip(const bool opening)
    {
        // The tooltip reads the list's signatures in the language's own way: a box with no list,
        // one nothing can be typed into, or a language that reads no signature, shows none.
        if (!m_completion || readOnly() == ReadOnly::Yes || !m_lineStates.language().parameters)
            return;
        m_parameterTooltipRequest.post(*this, opening, &CodeBox::updateParameterTooltip);
    }

    void CodeBox::updateParameterTooltip(const bool opening)
    {
        if (!opening && !isParameterTooltipVisible())
            return;

        const Syntax::Language& language = m_lineStates.language();
        const Syntax::IndentLines lines = sourceLines();
        const CaretLine line = caretLine();
        // A bracket typed inside a comment or a string opens no call.
        m_lineStates.tokensOf(line.lineIndex, line.text, m_lineTokens);
        if (!isParameterTooltipVisible()
            && Syntax::completionBlocked(m_lineTokens, line.caretOffsetInLine))
        {
            hideParameterTooltip();
            return;
        }
        const std::optional<Syntax::CompletionCall> call =
            Syntax::enclosingCallAt(language, lines, line.lineIndex, line.caretOffsetInLine);
        if (!call)
        {
            hideParameterTooltip();
            return;
        }
        // The text's own routines are read as the tooltip opens; a tooltip up keeps its reading.
        if (!isParameterTooltipVisible())
            refreshDeclarationsIfNeeded();
        const std::size_t caret = line.lineStartOffset + line.caretOffsetInLine;
        const Syntax::CompletionEntry* entry = Syntax::resolveCallee(language, *m_completion,
            m_declarations, call->callee, caret);
        if (!entry)
        {
            hideParameterTooltip();
            return;
        }
        // A routine with no parameters says so. Any other name whose signature lists none - a type
        // or a class cast, a property with no index, a variable - shows nothing.
        const Syntax::SignatureParameters parameters = language.parameters(entry->signature);
        if (parameters.nameRanges.empty() && !entry->isRoutine())
        {
            hideParameterTooltip();
            return;
        }

        ensureParameterTooltip();
        m_parameterTooltip->content().setCall(*entry, parameters, call->argumentIndex);
        // Above the caret's line, from where the call's bracket stands - on that line, which
        // may be one above. In the form's coordinates, which a placement is stated in. A list
        // that stands above the line, for want of room below it, leaves the tooltip the side below.
        const FloatRect anchor = popupAnchor(caret,
            lines.start(call->openingLineIndex) + call->openingBracketOffset);
        const bool listAbove = m_completionList.has_value() && m_completionList->isAboveAnchor();
        m_parameterTooltip->placeUnder(anchor, {
            .placement = listAbove ? FormPlacement::BottomLeft : FormPlacement::Top,
            .clearance = 2.0f,
            .matchAnchorWidth = false
        });
        if (!isParameterTooltipVisible())
            m_parameterTooltip->show();
    }

    void CodeBox::hideParameterTooltip()
    {
        // A request still pending would put the tooltip back up after it was taken down.
        m_parameterTooltipRequest.cancel();
        if (isParameterTooltipVisible())
            m_parameterTooltip->hide();
    }

    void CodeBox::ensureParameterTooltip()
    {
        if (m_parameterTooltip.has_value())
            return;
        m_parameterTooltip.emplace(
            appContext(),
            // A window the pointer goes through, standing beside the list's own without taking
            // its place as the popup on the box - which one window at a time is.
            WindowRole::Tooltip,
            this,
            ClickTarget::Parent,
            Elements::Tooltip,
            WordWrap::Yes
        );
        // Sized by the signature it shows, which changes under it as the caret moves.
        m_parameterTooltip->setAutoFit(AutoFit::Yes);
    }

    CodeBox::CaretLine CodeBox::caretLine() const
    {
        const TextLineColumn position = caretLineColumn();
        const std::size_t line = position.line - 1;
        return {
            .lineIndex = line,
            .lineStartOffset = m_lineStates.lineStart(line),
            .text = m_lineStates.lineText(text().plainText(), line),
            .caretOffsetInLine = position.column - 1,
        };
    }

    void CodeBox::connectCodeActions()
    {
        bindAction(*this, StdActions::reindent, [this] {
            return readOnly() == ReadOnly::No;
        }, [this] { reindentLines(); });
        bindAction(*this, StdActions::toggleComment, [this] {
            return readOnly() == ReadOnly::No && !lineCommentMarker().empty();
        }, [this] { toggleComment(); });
    }

    std::wstring_view CodeBox::lineCommentMarker() const
    {
        for (const Syntax::CommentRule& rule : m_lineStates.language().comments)
        {
            if (rule.close.empty() && !rule.open.empty())
                return rule.open;
        }
        return {};
    }

    void CodeBox::toggleComment()
    {
        const std::wstring_view marker = lineCommentMarker();
        if (readOnly() == ReadOnly::Yes || marker.empty())
            return;
        ensureCaret();
        const TextRange selection = selectedRange();
        const Syntax::IndentLines lines = sourceLines();
        const auto [first, last] = lines.coveredLines(selection);

        bool uncomment = true;
        for (std::size_t line = first; line <= last; ++line)
        {
            const std::wstring_view lineText = lines.text(line);
            const std::wstring_view content = ClaFi::leftTrimmedView(lineText, L" \t");
            if (!content.empty() && !content.starts_with(marker))
            {
                uncomment = false;
                break;
            }
        }

        const std::wstring_view plain = lines.originalText();
        std::size_t selectionStart = selection.start;
        std::size_t selectionEnd = selection.end();
        std::size_t replacementStart = std::wstring_view::npos;
        std::size_t copiedThrough = 0;
        std::wstring replacement;
        std::size_t changedLines = 0;
        for (std::size_t line = first; line <= last; ++line)
        {
            const std::wstring_view lineText = lines.text(line);
            const std::size_t blanks = ClaFi::countLeadingBlanks(lineText);
            if (blanks == lineText.size())
                continue;

            const std::size_t markerPosition = lines.start(line) + blanks;
            if (replacementStart == std::wstring_view::npos)
            {
                replacementStart = markerPosition;
                copiedThrough = markerPosition;
            }
            replacement.append(plain.substr(copiedThrough, markerPosition - copiedThrough));
            std::size_t removed = 0;
            std::size_t added = 0;
            if (uncomment)
            {
                removed = marker.size();
                if (blanks + removed < lineText.size() && lineText[blanks + removed] == L' ')
                    ++removed;
            }
            else
            {
                replacement.append(marker);
                replacement.push_back(L' ');
                added = marker.size() + 1;
            }
            copiedThrough = markerPosition + removed;
            ++changedLines;

            const auto moveEndpoint = [markerPosition, removed, added](
                const std::size_t original, std::size_t& adjusted){
                if (original > markerPosition)
                    adjusted = adjusted - std::min(original - markerPosition, removed) + added;
            };
            moveEndpoint(selection.start, selectionStart);
            moveEndpoint(selection.end(), selectionEnd);
        }
        if (!changedLines)
            return;

        const EditSelection landing = {
            .range = { selectionStart, selectionEnd - selectionStart },
            .caretOnLeft = editProps()->caretOnLeft,
        };
        applyEdit({ replacementStart, copiedThrough - replacementStart }, Text{ replacement },
            EditKind::Replace, linesStepName(uncomment ? L"Uncomment" : L"Comment", changedLines),
            landing);
    }

    TextRange CodeBox::selectedRange() const
    {
        return isInEditMode() ? selection() : TextRange{ 0, 0 };
    }

    Syntax::IndentLines CodeBox::sourceLines() const
    {
        // Asked first: it brings the layout, and with it the line states, into step with an edit
        // the layout has not been told about yet - see caretLine.
        std::ignore = caretLineColumn();
        return Syntax::IndentLines{ m_lineStates, text().plainText() };
    }

    void CodeBox::applyIndentEdit(const std::optional<Syntax::IndentEdit>& edit,
        const EditKind kind, const Text& stepName)
    {
        if (!edit.has_value())
            return;
        const EditSelection landing = {
            .range = edit->selection,
            .caretOnLeft = edit->caretOnLeft,
        };
        applyEdit(edit->replaced, Text{ edit->inserted }, kind, stepName, landing);
    }

    void CodeBox::indentWithTab()
    {
        const TextRange range = ensureCaret();
        const TextRange selection = selectedRange();
        const Syntax::IndentLines lines = sourceLines();
        const std::size_t line = lines.lineAt(selection.start);
        const std::size_t lineStart = lines.start(line);
        const std::wstring_view lineText = lines.text(line);
        // A selection reaching past its line, or holding the whole of one, moves lines instead.
        const bool withinLine = selection.end() <= lineStart + lineText.size();
        const bool wholeLine = selection.start == lineStart
            && selection.end() == lineStart + lineText.size();
        if (selection.length && (!withinLine || wholeLine))
        {
            shiftIndentation(false);
            return;
        }
        const std::size_t column = Syntax::columnAt(lineText, selection.start - lineStart);
        const std::wstring blanks = Syntax::textToNextTabStop(column, indentUnitInUse());
        applyEdit(range, Text{ blanks }, range.length ? EditKind::Replace : EditKind::Typing);
    }

    void CodeBox::shiftIndentation(const bool isOutdent)
    {
        ensureCaret();
        const TextRange selection = selectedRange();
        Syntax::IndentLines lines = sourceLines();
        const auto [first, last] = lines.coveredLines(selection);
        applyIndentEdit(Syntax::shiftEdit(lines, first, last, isOutdent, indentUnitInUse(),
            selection, editProps()->caretOnLeft), EditKind::Replace,
            linesStepName(isOutdent ? L"Outdent" : L"Indent", last - first + 1));
    }

    Text CodeBox::linesStepName(const std::wstring_view verb, const std::size_t lines)
    {
        Text result{};
        result << verb << L' ';
        result << ColoredText{ InkWell::accentInk(), lines, lines == 1 ? L" line" : L" lines" };
        return result;
    }

    bool CodeBox::unindentAtCaret()
    {
        const TextRange selection = selectedRange();
        const EditProps* edit = editProps();
        if (!edit || !edit->hasCaret() || selection.length)
            return false;
        const CaretLine line = caretLine();
        const std::optional<TextRange> blanks =
            Syntax::unindentRange(line.text, line.caretOffsetInLine, indentUnitInUse().width);
        if (!blanks.has_value() || blanks->length < 2)
            return false;
        applyEdit({ line.lineStartOffset + blanks->start, blanks->length },
            Text{}, EditKind::DeletingBack);
        return true;
    }

    void CodeBox::realignFinishedWord(const bool byCharacter)
    {
        const CaretLine line = caretLine();
        const Syntax::Language& language = m_lineStates.language();
        bool finished = Syntax::firstWordEndsAt(language, line.text, line.caretOffsetInLine);
        if (byCharacter && line.caretOffsetInLine != 0)
            finished = finished
                || Syntax::firstWordEndsAt(language, line.text, line.caretOffsetInLine - 1);
        if (!finished)
            return;
        Syntax::IndentLines lines = sourceLines();
        applyIndentEdit(Syntax::realignEdit(lines, line.lineIndex, indentUnitInUse(),
            line.lineStartOffset + line.caretOffsetInLine), EditKind::Automatic);
    }

    void CodeBox::indentAfterBreak()
    {
        const CaretLine line = caretLine();
        if (line.lineIndex == 0 || line.caretOffsetInLine != 0)
            return;
        Syntax::IndentLines lines = sourceLines();
        applyIndentEdit(Syntax::breakEdit(lines, line.lineIndex, indentUnitInUse()),
            EditKind::Automatic);
    }
}
