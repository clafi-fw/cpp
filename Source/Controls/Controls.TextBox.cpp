module ClaFi.Controls.TextBox;

import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.DropList;
import ClaFi.Controls.Menu;
import ClaFi.Icons.MessageIcons;
import ClaFi.StdActions;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Controls.Label;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // AcceptEditEvent

    AcceptEditEvent::AcceptEditEvent(Control& askedBy, const Text& text)
        :
        askedBy{ askedBy },
        text{ text }
    {
    }

    void AcceptEditEvent::refuse(const std::wstring_view why)
    {
        m_refused = true;
        m_reason = why;
    }

    void AcceptEditEvent::refuse()
    {
        m_refused = true;
    }

    void TextBox::setDropList(DropListPickHandler onPick, const DropListOptions options,
        std::function<void()> onPlacement)
    {
        hideList();
        m_suggestions.reset();
        m_list = onPick ? std::make_unique<DropList>(*this, std::move(onPick), options) : nullptr;
        if (m_list)
            m_list->setPlacementCallback(std::move(onPlacement));
    }

    void TextBox::showList(DropListItems items, const std::optional<std::size_t> highlightedIndex,
        const FormPlacement placement, const Control* anchor)
    {
        // A provider can only interpret indices into its own results.
        if (!m_suggestions)
            displayList(std::move(items), highlightedIndex, placement, anchor);
    }

    void TextBox::showList(DropListItems items, const std::optional<std::size_t> highlightedIndex,
        const FormPlacement placement, const FloatRect& anchor)
    {
        if (!m_suggestions && canShowList())
            m_list->show(std::move(items), highlightedIndex, placement, anchor);
    }

    std::optional<std::size_t> TextBox::highlightedListIndex()
    {
        return m_list ? m_list->highlightedIndex() : std::nullopt;
    }

    void TextBox::highlightListItem(const std::size_t itemIndex)
    {
        if (m_list)
            m_list->highlightItem(itemIndex);
    }

    void TextBox::hideList()
    {
        if (m_suggestions)
            m_suggestions->refresh.cancel();
        if (m_list)
            m_list->hide();
    }

    bool TextBox::isListOpen() const
    {
        return m_list && m_list->isOpen();
    }

    bool TextBox::isListAboveAnchor() const
    {
        return m_list && m_list->isAboveAnchor();
    }

    bool TextBox::hasListItems() const
    {
        return m_list && !m_list->items().empty();
    }

    void TextBox::setSuggestionProvider(EditSuggestionProvider* provider, SuggestionOptions options)
    {
        if (!provider)
        {
            setDropList({});
            return;
        }
        setDropList([this](const DropListPick& picked) {
            applySuggestion(picked.itemIndex);
        }, options.list);
        m_suggestions = std::make_shared<Suggestions>(*provider, std::move(options));
    }

    void TextBox::showAllSuggestions()
    {
        if (!m_suggestions || !canShowList())
            return;
        // A pending refresh would immediately narrow the list.
        m_suggestions->refresh.cancel();
        showSuggestions(SuggestionRequest::All);
    }

    void TextBox::setErrorMessage(std::wstring_view value)
    {
        m_errorMessage = value;
    }

    void TextBox::showErrorMessage()
    {
        if (m_errorMessage.empty())
            return;
        ContextMessage::show(*this, Icons::messageText(MessageIcon::Error, m_errorMessage));
    }

    void TextBox::focusChanged()
    {
        TextBoxBase::focusChanged();
        if (isFocused())
            ensureCaret();
        else
            hideList();
        caretMoved();
    }

    void TextBox::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_errorMessage.empty())
        {
            TextBoxBase::nestedAdjustTooltip(event);
            return;
        }
        // A refusal refers to the field even when the pointer is over a link inside it.
        event.text << Icons::messageText(MessageIcon::Error, m_errorMessage);
        event.placement = FormPlacement::BottomLeft;
        event.anchorRect = boundsInForm();
    }

    void TextBox::clearErrorMessage()
    {
        if (m_errorMessage.empty())
            return;
        m_errorMessage.clear();
        Tooltip::stopAndHide();
    }

    FloatPoint TextBox::textOriginInForm() const
    {
        return textBounds(formContext(), boundsInForm()).topLeft();
    }

    bool TextBox::takesLineBreaks(const KeyModifiers modifiers) const
    {
        if (m_readOnly == ReadOnly::Yes)
            return false;
        return modifiers.shift || m_enterBehavior == EnterBehavior::LineBreak
            || (m_enterBehavior == EnterBehavior::Automatic
                && editModeSwitching() == EditModeSwitching::No);
    }

    void TextBox::nestedKeyDown(KeyDownEvent& event)
    {
        clearErrorMessage();
        TextBoxBase::nestedKeyDown(event);
    }

    // **Clamped**, because a position is only ever a position in some text. A host writing a new
    // text into the box names one against the text it is writing, and the box holds that text only
    // once the write has happened. The remembered column belongs to a run of vertical presses, and
    // this is not one - see editModeKeyDown.
    void TextBox::setSelection(const std::size_t otherPos, const std::size_t caretPos)
    {
        const std::size_t size = text().plainText().size();
        m_editProps.targetX.reset();
        setSelectionKeepingColumn(std::min(otherPos, size), std::min(caretPos, size));
    }

    std::size_t TextBox::caretPos() const
    {
        // The start of the text is where a caret that was never placed belongs - the same answer
        // ensureCaret gives an edit made in a box nobody has clicked in yet.
        const std::size_t pos = m_editProps.hasCaret() ? m_editProps.caretPos() : 0;
        // selRange.length holds k_maxSize while the whole text is selected, so a caret at the far
        // end of that range names a position past the last character. The end of the text is what
        // it stands for.
        return std::min(pos, text().plainText().size());
    }

    TextRange TextBox::selection() const
    {
        if (!m_editProps.hasCaret())
            return { 0, 0 };
        return m_editProps.selRange.clampedTo(text().plainText().size());
    }

    TextSelection TextBox::selectionEndpoints() const
    {
        return { selection(), caretPos() };
    }

    std::wstring_view TextBox::selectedPlainText() const
    {
        return selection().viewOf(text().plainText());
    }

    void TextBox::setReadOnly(ReadOnly value)
    {
        if (value == m_readOnly)
            return;
        m_readOnly = value;
        if (value == ReadOnly::Yes)
        {
            hideList();
            m_textAtEntry.reset();
        }
        else if (isInEditMode() && editModeSwitching() == EditModeSwitching::Yes)
            beginEdit();
        invalidateEditActions();
    }

    void TextBox::setPlaceholderText(PlaceholderText value)
    {
        m_placeholderText = std::move(value);
        invalidateFormAlign();
    }

    void TextBox::pasteClipboardText()
    {
        Transfer::Offer* offer = formContext().clipboard().offer();
        if (!offer)
            return;

        // Walked in the order pasteFormats states. Each asks for nothing unless the clipboard can
        // answer it, so at most one of them reads.
        std::optional<Text> pasted = Transfer::readStyledText(*offer, text().styles().parent());
        if (!pasted.has_value())
        {
            const std::optional<std::wstring> plain =
                Transfer::readContent<Transfer::PlainText>(*offer);
            if (plain.has_value())
                pasted = Text{ plain.value() };
        }
        if (!pasted.has_value() || m_readOnly == ReadOnly::Yes || !acceptPaste(*pasted))
            return;

        const TextRange range = selection();
        if (applyEdit(range, *pasted, EditKind::Replace, Text{ L"Paste" }))
            textPasted({ range.start, pasted->plainText().size() });
    }

    bool TextBox::isValidSingleLine(const std::wstring_view value)
    {
        return value.find_first_of(L"\r\n\0", 0, 3) == value.npos;
    }

    void TextBox::showSingleLineError(const std::wstring_view refusal)
    {
        setErrorMessage(refusal.empty() ? L"Enter the value on one line." : refusal);
        if (form().visible())
            showErrorMessage();
    }

    bool TextBox::replaceSelectedText(const std::wstring_view value)
    {
        return applyEdit(selection(), Text{ value }, EditKind::Replace);
    }

    bool TextBox::replaceAllText(const std::wstring_view value)
    {
        // Selecting everything first would notify listeners and save that selection for undo.
        return applyEdit({ 0, text().plainText().size() }, Text{ value }, EditKind::Replace);
    }

    std::size_t TextBox::undoDepth() const
    {
        if (m_readOnly == ReadOnly::Yes)
            return 0;
        return m_history.undoDepth();
    }

    std::size_t TextBox::redoDepth() const
    {
        if (m_readOnly == ReadOnly::Yes)
            return 0;
        return m_history.redoDepth();
    }

    void TextBox::writeUndoStep(const std::size_t i, Text& text) const
    {
        m_history.writeUndoStep(i, text);
    }

    void TextBox::writeRedoStep(const std::size_t i, Text& text) const
    {
        m_history.writeRedoStep(i, text);
    }

    void TextBox::undo(const std::size_t steps)
    {
        if (m_readOnly == ReadOnly::Yes)
            return;
        const TextStamp before = text().stamp();
        finishUndoRedo(m_history.undo(text(), steps), before);
    }

    void TextBox::redo(const std::size_t steps)
    {
        if (m_readOnly == ReadOnly::Yes)
            return;
        const TextStamp before = text().stamp();
        finishUndoRedo(m_history.redo(text(), steps), before);
    }

    bool TextBox::goToAnchor(std::wstring_view name)
    {
        const std::optional<TextRange> anchor = text().anchorRange(name);
        if (!anchor.has_value())
            return false;

        m_backHistory.push_back(captureJumpHistoryEntry());
        m_forwardHistory.clear();
        setSelection(anchor->start, anchor->end());
        // The view moves last, once the selection is written - the order nestedKeyDown keeps.
        scrollLineToTop(anchor->start);
        return true;
    }

    void TextBox::goBack()
    {
        if (m_backHistory.empty())
            return;
        m_forwardHistory.push_back(captureJumpHistoryEntry());
        const JumpHistoryEntry entry = m_backHistory.back();
        m_backHistory.pop_back();
        restoreJumpHistoryEntry(entry);
    }

    void TextBox::goForward()
    {
        if (m_forwardHistory.empty())
            return;
        m_backHistory.push_back(captureJumpHistoryEntry());
        const JumpHistoryEntry entry = m_forwardHistory.back();
        m_forwardHistory.pop_back();
        restoreJumpHistoryEntry(entry);
    }

    // Read without syncing: the measure that runs ahead of every align has stated the text, and a
    // sync to the bounds the body is about to leave would have its fit read again at the paint.
    ScrollMetrics TextBox::scrollMetrics() const
    {
        ScrollMetrics result{};
        result.stepSize.y = scaler().unScale(m_layout.lastLineHeight());
        return result;
    }

    const EditProps* TextBox::editProps() const
    {
        if (isInEditMode())
            return &m_editProps;
        return nullptr;
    }

    // The view moves last, once the selection is written - the order nestedKeyDown keeps. The
    // match is the selection, so the box is in edit mode and the current item wherever that is
    // kept.
    void TextBox::showSearchMatch(std::size_t, const TextRange range)
    {
        setEditMode(EditMode::Yes);
        makeCurrentItem(ScrollIntoView::No);
        setSelection(range.start, range.end());
        scrollIntoView();
    }

    void TextBox::hideSearchMatch(std::size_t, const TextRange range)
    {
        if (m_editProps.selRange != range)
            return;
        setCaretPos(m_editProps.caretPos());
        setEditMode(EditMode::No);
    }

    CursorShape TextBox::cursor() const
    {
        if (!enabled(true))
            return CursorShape::Arrow;
        return m_layout.hoveredLink().length ? CursorShape::Hand : CursorShape::IBeam;
    }

    // The placeholder goes through the engine's cache with no edit state, so the caret and the
    // selection are drawn once, by the box's own layout over it.
    DrawTextResult TextBox::drawText(PaintEvent& event, const FloatRect& textBounds,
        const Text& text)
    {
        if (text.empty() && !m_placeholderText.empty())
        {
            const Text shown{ ColoredText{ InkGrade::Muted, m_placeholderText } };
            textEngine().drawText(event.controlContext(), textBounds, shown, textAnchor(), nullptr,
                wordWrap(), textFormat());
        }
        return TextBoxBase::drawText(event, textBounds, text);
    }

    // **A flex space is measured at its floor**, in the Calculate phase the engine measures a
    // Label's text in. The box's own layout is built for the paint, where a flex space takes the
    // room its line has over: measured on it, the text claims the whole width it is asked at, and a
    // measuring pass asks at an unbounded one.
    ScaledSize TextBox::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        const ScaledSize measured = text.hasFlexSpace()
            ? textEngine().measureText(event.formContext(), text, maxDimensions, true, wordWrap(),
                textFormat())
            : TextBoxBase::measureText(event, maxDimensions, text);
        if (!text.empty() || m_placeholderText.empty())
            return measured;

        const ScaledSize placeholderSize = textEngine().measureText(event.formContext(),
            m_placeholderText, maxDimensions, false, wordWrap(), textFormat());
        return measured.componentMax(placeholderSize);
    }

    void TextBox::nestedContextPopup(ContextPopupEvent& event)
    {
        // The menu is about the caret or the selection, which the mode shows - ahead of the link
        // menu below, which answers before the base is reached.
        enterEditMode(EditModeTrigger::PressOrContextMenu);
        // Outside the selection the click states a new caret, as a left one does. Inside it, the
        // click is aimed at the selection the menu's Copy and Cut act on, and placing a caret
        // there would collapse the range before the menu is even up.
        if (!mousePosInSelection())
            setCaretPosFromMouse();

        // The application gets first refusal, and a handler that stops the event has replaced
        // the menu outright.
        TextBoxBase::nestedContextPopup(event);
        if (event.propagationStopped())
            return;

        ActionList items{
            &StdActions::undo,
            &StdActions::redo,
            nullptr,
            &StdActions::cut,
            &StdActions::copy,
            &StdActions::paste,
            &StdActions::del,
            nullptr,
            &StdActions::selectAll,
        };

        Menu::executeContext(*this, event, items,
            bindEventMethod<AdjustContextPopupEvent>(this, &TextBox::adjustContextPopup),
            {
                .whenEmpty = EmptyContextMenu::Open,
                .commandBar = { &StdActions::cut, &StdActions::copy, &StdActions::paste,
                    &StdActions::selectAll, &StdActions::del }
            });
    }

    void TextBox::editModeKeyDown(KeyDownEvent& event)
    {
        TextBoxBase::editModeKeyDown(event);
        if (m_list && m_readOnly == ReadOnly::No)
        {
            handleListKey(event);
            if (event.handled)
                return;
        }
        emitEvent(event);
        if (event.handled || event.propagationStopped())
            return;

        // The jump history. With nothing to go back or forward to the key is left unhandled, so
        // it carries on to whatever stands above the box.
        const bool back = Shortcut{ Keys::Left, { .alt = true } }.matches(event);
        if (back || Shortcut{ Keys::Right, { .alt = true } }.matches(event))
        {
            if (back ? !canGoBack() : !canGoForward())
                return;
            if (back)
                goBack();
            else
                goForward();
            event.handled = true;
            return;
        }

        ensureCaret();

        // don't know, why I still have that handled member there
        event.handled = true;
        bool toLeft = false;

        // The remembered x is what holds a run of vertical presses to one column. Every other key
        // states a new column, including the ones that turn out to move nothing.
        const bool verticalKey = event.key == Keys::Up
            || event.key == Keys::Down
            || event.key == Keys::Prior
            || event.key == Keys::Next;
        if (!verticalKey)
            m_editProps.targetX.reset();

        // Both keys change the text, which a read-only box does not, so it leaves them unhandled
        // rather than swallowing them: they carry on to the form's shortcut scopes, where
        // StdActions::del is bound to Delete and something standing above the box may be what the
        // key is about. The box claims that action and reports it disabled, so the scope walk
        // passes it by - see connectEditActions.
        if (m_readOnly == ReadOnly::Yes && (event.key == Keys::Delete || event.key == Keys::BackSpace))
        {
            event.handled = false;
            return;
        }

        switch (event.key)
        {

        case Keys::Delete:
        {
            // Shift+Delete is Cut, an action like Ctrl+X - see connectEditActions.
            if (event.modifiers.shift && !event.modifiers.ctrl)
            {
                event.handled = false;
                return;
            }
            // The key is answered here rather than left to the Delete action, which removes
            // the selection and only that. With nothing selected this key deletes forward, by
            // a character or by a word, and that is a meaning of its own - the action is what
            // a menu item and a toolbar button reach, and it lands on applyEdit either way.
            //
            // Removing a selection is a step of its own to undo, because the user drew the
            // boundary it acted on. A run of the bare key is one step.
            //
            // The range the key names is a local, and the selection is left alone: undoing
            // the key puts the caret back where the user had it, and that is where it still
            // stands rather than around what the key is about to take out.
            TextRange range = selection();
            EditKind kind = EditKind::Replace;
            if (!range.length)
            {
                kind = EditKind::DeletingForward;
                const std::size_t from = range.start;
                const std::size_t to = event.modifiers.ctrl
                    ? textEngine().nextWord(text(), from)
                    : from + 1;
                range.length = std::min(to, text().plainText().size()) - from;
            }
            // A caret at the end of the text names nothing to remove, and an edit of no
            // characters would still take a place in the history.
            if (!range.length)
                return;
            applyEdit(range, Text{}, kind);
            return;
        }

        case Keys::BackSpace:
        {
            TextRange range = selection();
            EditKind kind = EditKind::Replace;
            if (!range.length)
            {
                kind = EditKind::DeletingBack;
                const std::size_t to = range.start;
                if (!to)
                    return;
                const std::size_t from = event.modifiers.ctrl
                    ? textEngine().prevWord(text(), to)
                    : to - 1;
                range = { from, to - from };
            }
            if (!range.length)
                return;
            applyEdit(range, Text{}, kind);
            return;
        }

        // The edit actions are answered as actions rather than here, so that a shortcut and a
        // menu item carrying the same action reach one implementation - see connectEditActions.
        // Left unhandled, the key carries on to the form's shortcut scopes, which resolve the
        // subject back to this control. These labels state that; `default` below would leave
        // them unhandled anyway.
        case 'A':
        case 'C':
        case 'X':
        case 'V':
        case 'Y':
        case 'Z':
        case Keys::Insert:
            event.handled = false;
            return;

        case Keys::Left:
        case Keys::Up:
        case Keys::Prior:
        case Keys::Home:
            toLeft = true;
            [[fallthrough]];
        case Keys::Right:
        case Keys::Down:
        case Keys::Next:
        case Keys::End:
            if ((!event.modifiers.shift && !event.modifiers.ctrl) || !selection().hasText())
                m_editProps.caretOnLeft = toLeft;
            break;

        case Keys::Return:
            if (followLinkAtCaret(event))
                return;
            event.handled = false;
            break;

        default:
            event.handled = false;
        }
        if (event.handled)
        {
            const TextSelection selected = selectionEndpoints();
            std::size_t caretPos = selected.caret;

            const FormContext& formContext = this->formContext();
            const FloatRect textBounds = textBoundsInControl();
            // A page press names the screenful the view is moved by, which is more than the rect
            // the caret alone would ask for. Every other key leaves this empty and the caret
            // answers for itself.
            std::optional<FloatRect> pageRect;

            switch (event.key)
            {
            case Keys::Left:
                if (event.modifiers.ctrl)
                    caretPos = textEngine().prevWord(text(), caretPos);
                else if (caretPos && (event.modifiers.shift || !selected.range.hasText()))
                    --caretPos;
                m_editProps.affinityTrailing = false;
                break;

            case Keys::Right:
                if (event.modifiers.ctrl)
                    caretPos = textEngine().nextWord(text(), caretPos);
                else if (event.modifiers.shift || !selected.range.hasText())
                    ++caretPos;
                m_editProps.affinityTrailing = false;
                break;

            case Keys::Home:
                if (event.modifiers.ctrl)
                    caretPos = 0;
                else
                    caretPos = rowHome({ caretPos, m_editProps.affinityTrailing });
                m_editProps.affinityTrailing = false; // Home **always** snaps to start of line
                break;

            case Keys::End:
                if (event.modifiers.ctrl)
                    caretPos = text().plainText().size();
                else
                    caretPos = syncedLayout(formContext, textBounds).rowEnd(
                        { caretPos, m_editProps.affinityTrailing });
                m_editProps.affinityTrailing = true; // End **always** snaps to end of line
                break;

            case Keys::Up:
            case Keys::Down:
            {
                rememberTargetX(textBounds, caretPos);
                const ScrollDirection dir = event.key == Keys::Up
                    ? ScrollDirection::ToBegin
                    : ScrollDirection::ToEnd;
                const CaretHit hit = posOnNextRow(textBounds,
                    { caretPos, m_editProps.affinityTrailing }, dir);

                caretPos = hit.pos;
                m_editProps.affinityTrailing = hit.trailing;
                break;
            }

            case Keys::Prior:
            case Keys::Next:
            {
                rememberTargetX(textBounds, caretPos);
                const ScrollDirection dir = event.key == Keys::Prior
                    ? ScrollDirection::ToBegin
                    : ScrollDirection::ToEnd;
                const PageMove move = posOnNextPage(textBounds,
                    { caretPos, m_editProps.affinityTrailing }, dir);

                caretPos = move.hit.pos;
                m_editProps.affinityTrailing = move.hit.trailing;
                pageRect = move.page;
                break;
            }
            }

            caretPos = std::min(caretPos, text().plainText().size());
            setSelectionKeepingColumn(event.modifiers.shift ? selected.anchor() : caretPos, caretPos);

            // Everything read out of the layout has been written back, so the view may move now.
            // A scroll changes where the caret sits on the form, and nothing below reads it.
            if (pageRect.has_value())
                scrollIntoView(pageRect.value());
            else
                scrollIntoView();
        }
    }

    void TextBox::setSavedText(const Text& value)
    {
        // A refresh of a form can repeat the original value while a draft awaits correction.
        if (m_textAtEntry)
        {
            if (value == *m_textAtEntry)
                return;
            m_textAtEntry = value;
        }
        clearErrorMessage();
        if (value != text())
        {
            hideList();
            text() = value;
            m_history.clear();
            invalidateEditActions();
        }
    }

    void TextBox::beginEdit()
    {
        m_history.endEditRun();
        if (readOnly() == ReadOnly::No && !m_textAtEntry)
            m_textAtEntry = text();
    }

    EditResult TextBox::submitEdit(Control& askedBy, const bool submitUnchanged)
    {
        // A handler may open a question of its own. Losing focus there is not a second offer.
        if (m_submitting)
            return EditResult::Refused;
        // A successful handler may refresh the box with the value it actually saved.
        auto original = std::exchange(m_textAtEntry, std::nullopt);
        if (readOnly() == ReadOnly::Yes || !hasEventListeners<AcceptEditEvent>())
            return EditResult::Accepted;
        if (!submitUnchanged && original && text() == *original)
            return EditResult::Canceled;

        AcceptEditEvent event{ askedBy, text() };
        m_submitting = true;
        emitEvent(event);
        m_submitting = false;
        setErrorMessage(event.reason());
        if (!event.refused())
            return EditResult::Accepted;

        m_textAtEntry = std::move(original);
        // A popup can make its first submission after its window has closed.
        if (form().visible())
            showErrorMessage();
        return EditResult::Refused;
    }

    void TextBox::editModeCharPress(CharPressEvent& event)
    {
        std::wstring_view characters;
        if (event.character() == Keys::Return)
        {
            // SearchBox handles Shift+Enter on key down. Filter only the character here.
            if (m_allowLineBreaks == AllowLineBreaks::No)
                return;
            characters = L"\n";
        }
        else
        {
            if (!std::iswprint(event.character()))
                return;
            characters = std::wstring_view{ &event.character(), 1 };
        }
        // A run of plain typing is one step to undo. A character written over a selection is a
        // step of its own: the user drew the boundary it replaced.
        const TextRange range = ensureCaret();
        const EditKind kind = range.length
            ? EditKind::Replace
            : EditKind::Typing;
        if (m_typingStyle && !range.length && m_typingStyleAt == range.start)
        {
            const Text inserted{
                text().styles(), ScopedText<std::wstring_view&>{ typingStyle(), characters }
            };
            applyEdit(range, inserted, kind);
        }
        else
        {
            applyEdit(range, Text{ characters }, kind);
        }
    }

    void TextBox::editModeEntered(const EditModeTrigger trigger)
    {
        beginEdit();
        invalidateEditActions();
        if (trigger == EditModeTrigger::ReturnKey)
            selectAll();
    }

    bool TextBox::tryAcceptEdit()
    {
        if (m_submitting)
            return false;
        // On focus loss leave the draft for the next entry. Escape still restores the original.
        return submitEdit(*this) != EditResult::Refused || !isFocused();
    }

    void TextBox::editModeLeft(const bool accepted)
    {
        hideList();
        invalidateEditActions();
        if (accepted)
            return;
        clearErrorMessage();
        const auto saved = std::exchange(m_textAtEntry, std::nullopt);
        if (saved && text() != *saved)
            applyEdit({ 0, text().plainText().size() }, *saved, EditKind::Restore,
                Text{ L"Cancel edit" });
    }

    bool TextBox::applyEdit(const TextRange range, const Text& inserted, const EditKind kind,
        const Text& stepName, const std::optional<EditSelection>& landing)
    {
        if (m_readOnly == ReadOnly::Yes)
            return false;
        // Escape restores the original value supplied by the host.
        if (m_allowLineBreaks == AllowLineBreaks::No && kind != EditKind::Restore
            && !isValidSingleLine(inserted.plainText()))
        {
            showSingleLineError();
            return false;
        }

        const EditSelection before = currentEditSelection();

        // The layout and the history must use the same clamped range.
        const TextEdit thisEdit{
            .replacedRange = range.clampedTo(text().plainText().size()),
            .insertedLength = inserted.plainText().size(),
        };
        // A held key can produce several edits between paints. The layout needs their combined range.
        m_pendingEdit = m_pendingEdit.has_value()
            ? TextEdit::merged(m_pendingEdit.value(), thisEdit)
            : thisEdit;
        adjustJumpHistoryForEdit(thisEdit);

        applySelection(m_history.replaceText(text(), kind, range, inserted, stepName,
            before, landing));
        textEdited();
        return true;
    }

    const TextLayer& TextBox::typingStyle() const
    {
        static const TextLayer inherited{};
        return m_typingStyle ? m_typingStyles[m_typingStyle - 1] : inherited;
    }

    void TextBox::formatSelection(const TextLayer& change, const Text& stepName)
    {
        if (m_readOnly == ReadOnly::Yes)
            return;
        if (!selection().length)
        {
            setTypingStyle(text().formattedLayer(typingStyle(), change), stepName);
            return;
        }
        if (!m_history.applyFormatting(text(), change, stepName, currentEditSelection()))
            return;
        m_pendingEdit.reset();
        textEdited();
    }

    void TextBox::setTypingStyle(const TextLayer& style, const Text& stepName)
    {
        if (m_readOnly == ReadOnly::Yes || selection().length || style == typingStyle())
        {
            return;
        }
        const EditSelection before = currentEditSelection();
        EditSelection after = before;
        after.range = { caretPos(), 0 };
        after.typingStyle = 0;
        if (style != TextLayer{})
        {
            const auto found = std::ranges::find(m_typingStyles, style);
            after.typingStyle = static_cast<std::size_t>(found - m_typingStyles.begin()) + 1;
            if (found == m_typingStyles.end())
            {
                m_typingStyles.push_back(style);
            }
        }
        m_history.recordSelectionChange(text(), stepName, before, after);
        applySelection(after);
        caretMoved();
    }

    bool TextBox::linksRequireCtrl() const
    {
        return readOnly() == ReadOnly::No;
    }

    bool TextBox::canShowList() const
    {
        return m_list && isInEditMode() && m_readOnly == ReadOnly::No;
    }

    void TextBox::displayList(DropListItems items, const std::optional<std::size_t> highlightedIndex,
        const FormPlacement placement, const Control* anchor)
    {
        if (canShowList())
            m_list->show(std::move(items), highlightedIndex, placement, anchor ? *anchor : *this);
    }

    void TextBox::handleListKey(KeyDownEvent& event)
    {
        if (m_suggestions)
        {
            // Shift+Enter stays available for a line break in a completion field.
            if (event.key == Keys::Return && event.modifiers.shift)
                return;
            if (isDropdownKey(event))
            {
                event.handled = true;
                showAllSuggestions();
                return;
            }
            if (event.key == Keys::Escape || event.key == Keys::Tab)
                m_suggestions->refresh.cancel();
        }
        m_list->handleKeyDown(event);
        if (event.handled || !m_suggestions)
            return;
        if (event.key == Keys::Down && m_suggestions->options.openOnDown)
        {
            const bool shouldConsumeDown = m_suggestions->options.consumeDownWhenEmpty;
            showAllSuggestions();
            event.handled = isListOpen() || shouldConsumeDown;
        }
        else if (event.key == Keys::Return)
            hideList();
    }

    void TextBox::updateSuggestions()
    {
        if (!isFocused() || !canShowList())
            return;
        const TextRange selected = selection();
        if (m_suggestions->options.onlyAtEnd
            && (selected.length || selected.start != text().plainText().size()))
        {
            hideList();
            return;
        }
        showSuggestions(SuggestionRequest::Typed);
    }

    void TextBox::showSuggestions(const SuggestionRequest request)
    {
        const std::weak_ptr<Suggestions> current = m_suggestions;
        EditSuggestions matches = m_suggestions->provider.suggest(text(), request);
        if (current.expired())
            return;
        const SuggestionOptions& options = m_suggestions->options;
        displayList(std::move(matches.items), matches.highlightedIndex, options.placement, options.anchor);
    }

    void TextBox::applySuggestion(const std::size_t itemIndex)
    {
        if (!isInEditMode() || m_readOnly == ReadOnly::Yes)
            return;
        // A provider can open a dialog. It or the edit handler can detach the provider.
        const std::weak_ptr<Suggestions> current = m_suggestions;
        const std::optional<std::wstring> value = m_suggestions->provider.replacementText(itemIndex);
        if (!value || current.expired() || !replaceAllText(*value))
            return;
        if (const auto suggestions = current.lock(); suggestions && suggestions->options.onPick)
            suggestions->options.onPick();
    }

    void TextBox::connectEditActions()
    {
        // Answered here rather than in nestedKeyDown, so that the shortcut and a menu item carrying
        // the same action reach one implementation. nestedKeyDown hands those keys on for exactly
        // this reason.
        //
        // Claiming says this control is what the action acts on; what it claims says whether it
        // can act right now. A box with nothing selected claims Cut and reports it disabled,
        // which is not the same as Cut being about something else.
        //
        // A read-only box claims the five commands that change the text just as it claims the
        // others, and reports them disabled. The box is still what Paste would have gone into,
        // and a claim that fell silent instead would hand the key to whatever stands above it.
        //
        // Copy asks only that there is text to take. With nothing selected the click selects
        // all of it first, so an empty selection means the whole box rather than nothing.
        const auto canRemove = [this] {
            return isInEditMode() && m_readOnly == ReadOnly::No && selection().hasText();
        };
        const auto hasText = [this] { return !text().empty(); };
        bindAction(*this, StdActions::cut, canRemove, [this](ActionClickEvent& event) {
            cutSelectedText(event.stamp);
        });
        bindAction(*this, StdActions::copy, hasText, [this](ActionClickEvent& event) {
            if (!selection().hasText())
            {
                selectAll();
            }
            copySelectedText(event.stamp);
        });
        bindAction(*this, StdActions::paste, [this] {
            return isInEditMode() && m_readOnly == ReadOnly::No
                && formContext().clipboard().findFormatMatch(pasteFormats()).has_value();
        }, [this] { pasteClipboardText(); });
        bindAction(*this, StdActions::del, canRemove, [this] { deleteSelectedText(); });
        bindAction(*this, StdActions::selectAll, hasText, [this] { selectAll(); });
        // An empty history disables both commands. No history lets the parent answer.
        StdActions::bindHistoryActions(*this, [this] {
            return isInEditMode() ? this : nullptr;
        });
    }

    bool TextBox::followsLinks(KeyModifiers modifiers) const
    {
        return TextBoxBase::followsLinks(modifiers) && (!linksRequireCtrl() || modifiers.ctrl);
    }

    bool TextBox::clickFollowsLink(const ClickEvent& event) const
    {
        return !selection().hasText() && TextBoxBase::clickFollowsLink(event);
    }

    std::optional<LinkSpan> TextBox::contextLink(const ContextPopupEvent& event) const
    {
        return event.mousePos ? TextBoxBase::contextLink(event) : linkAtCaret();
    }

    std::optional<LinkSpan> TextBox::linkAtCaret() const
    {
        if (!m_editProps.hasCaret())
            return std::nullopt;
        return text().linkAtCaret(caretPos());
    }

    // Handled before the follow, which may take the box down with the page it opens.
    bool TextBox::followLinkAtCaret(KeyDownEvent& event)
    {
        if (!followsLinks(event.modifiers))
            return false;
        const std::optional<LinkSpan> link = linkAtCaret();
        if (!link.has_value())
            return false;
        event.handled = true;
        followLink(*link, event.stamp);
        return true;
    }

    // An anchor in the box's own text is the box's to go to, and nobody is told about it: the caret
    // move that follows says where the box went. A name the text does not hold goes on to
    // OnLinkClick like any other target - a link to another page's anchor, say.
    void TextBox::followLink(const LinkSpan& link, const InputStamp stamp)
    {
        if (link.value.starts_with(L'#'))
        {
            const std::optional<Url> url = Url::Parse(link.value);
            if (url && goToAnchor(url->fragment()))
                return;
        }

        TextBoxBase::followLink(link, stamp);
    }

    void TextBox::writeLinkTooltip(AdjustTooltipEvent& event) const
    {
        // **The paragraph, not the anchor.** An anchor holds a few words - a clue's number, a
        // heading - and what the reader wants before jumping is what stands around them. Taken
        // in its looks through selectedText, without the newline that ends it, and cut as every
        // preview is.
        const std::wstring_view target = pointedLinkTarget();
        const std::optional<Url> url = target.starts_with(L'#') ? Url::Parse(target) : std::nullopt;
        const std::optional<TextRange> anchor = url ? text().anchorRange(url->fragment()) : std::nullopt;
        if (anchor.has_value())
        {
            TextRange paragraph = text().paragraphRangeAt(anchor->start);
            const std::wstring& plain = text().plainText();
            if (paragraph.length && plain[paragraph.last()] == L'\n')
                --paragraph.length;
            event.writePreview(text().selectedText(paragraph));
        }
    }

    void TextBox::appendLinkTooltip(Text& out) const
    {
        if (!linksRequireCtrl())
            return;
        out << L'\n';
        out << ColoredText{ InkGrade::Muted, L"Ctrl+click to follow" };
    }

    TextBox::JumpHistoryEntry TextBox::captureJumpHistoryEntry() const
    {
        // The view a glide is heading for, which is where the box stands once it settles - see
        // posOnNextPage.
        FloatRect view = visibleRectInControl();
        view.offset(viewTravelRemaining());
        const CaretHit top = caretHitAt(formContext(), textBoundsInControl(),
            { view.left, view.top + scaler().scaled8 });
        return {
            .selection = {
                m_editProps.selRange,
                m_editProps.caretOnLeft,
                m_editProps.affinityTrailing,
            },
            .viewTop = top.pos,
        };
    }

    void TextBox::restoreJumpHistoryEntry(const JumpHistoryEntry& entry)
    {
        // A host writing the text leaves the history standing, so an entry can refer to a position
        // past the end of what the box now holds. A box with no caret placed stays without one.
        const std::size_t size = text().plainText().size();
        EditSelection selection = entry.selection;
        if (selection.range.start != k_maxSize)
        {
            const TextRange bounded = selection.range.clampedTo(size);
            selection.range.start = bounded.start;
            if (selection.range.length != k_maxSize)
                selection.range.length = bounded.length;
        }
        applySelection(selection);
        m_editProps.targetX.reset();
        caretMoved();
        scrollLineToTop(std::min(entry.viewTop, size));
    }

    void TextBox::scrollLineToTop(std::size_t pos)
    {
        // A rect exactly as tall as the client area ScrollBox measures against - the viewport
        // inset by this margin at both ends. It fits only with its top against the top of that
        // area, so the view travels until the line stands there, whichever way it has to go. The
        // same request the page keys make - see posOnNextPage.
        const FloatRect line = caretRect(textBoundsInControl(), { pos, false });
        const float margin = scaler().scaled8;
        const float pageExtent = std::max(visibleRectInForm().height() - 2.0f * margin,
            line.height());
        scrollIntoView(FloatRect{ line.left, line.top, line.left, line.top + pageExtent });
    }

    void TextBox::adjustJumpHistoryForEdit(const TextEdit& edit)
    {
        // A position in what went collapses onto where it went from, and one after it moves by
        // what the text gained or lost.
        const std::size_t end = edit.replacedRange.end();
        const auto carried = [&edit, end](std::size_t pos){
            if (pos == k_maxSize || pos <= edit.replacedRange.start)
                return pos;
            if (pos < end)
                return edit.replacedRange.start;
            return pos - edit.replacedRange.length + edit.insertedLength;
        };

        for (JumpHistory* history : { &m_backHistory, &m_forwardHistory })
        {
            for (JumpHistoryEntry& entry : *history)
            {
                TextRange& range = entry.selection.range;
                if (range.length != k_maxSize)
                {
                    const std::size_t rangeEnd = carried(range.end());
                    range.start = carried(range.start);
                    range.length = rangeEnd - range.start;
                }
                entry.viewTop = carried(entry.viewTop);
            }
        }
    }

    void TextBox::clearJumpHistory()
    {
        m_backHistory.clear();
        m_forwardHistory.clear();
    }

    EditSelection TextBox::currentEditSelection() const
    {
        return { m_editProps.selRange, m_editProps.caretOnLeft, m_editProps.affinityTrailing,
            m_typingStyle };
    }

    void TextBox::finishUndoRedo(const std::optional<EditSelection>& selection,
        const TextStamp before)
    {
        if (!selection)
        {
            return;
        }
        applySelection(*selection);
        if (text().stamp() == before)
        {
            scrollIntoViewOnAlign();
            caretMoved();
            return;
        }
        m_pendingEdit.reset();
        if (m_history.lastUndoRedoReplacedText())
            clearJumpHistory();
        textEdited();
    }

    void TextBox::textEdited()
    {
        m_editProps.targetX.reset();
        clearLinkHover();
        invalidateFormAlign();
        scrollIntoViewOnAlign();
        restartCaretBlink();
        notifyCaretAndSelection();
        invalidateEditActions();
        if (m_suggestions && isInEditMode() && m_readOnly == ReadOnly::No)
        {
            if (m_suggestions->options.afterLayout)
            {
                m_suggestions->refresh.post(form(), [this] {
                    updateSuggestions();
                });
            }
            else
                updateSuggestions();
        }
        // A text edit handler may destroy the box. Send this event last.
        emitEvent<TextEditEvent>(*this);
    }

    void TextBox::caretMoved()
    {
        if (m_typingStyle && (selection().length || caretPos() != m_typingStyleAt))
        {
            m_typingStyle = 0;
        }
        m_history.endEditRun();
        restartCaretBlink();
        // A search started in a handler must use the new selection.
        invalidateSearchMatches();
        notifyCaretAndSelection();
        invalidateEditActions();
    }

    void TextBox::notifyCaretAndSelection()
    {
        emitEvent<CaretMoveEvent>(*this);

        // A caret handler can change the selection. Compare the range it leaves in the box.
        const TextRange current = selection();
        const TextRange previous = std::exchange(m_reportedSelection, current);
        if (current != previous && (previous.hasText() || current.hasText()))
            emitEvent<SelectionChangeEvent>(*this);
    }

    void TextBox::invalidateEditActions()
    {
        Action::invalidateAll({ StdActions::cut, StdActions::copy, StdActions::paste, StdActions::del, StdActions::selectAll });
        StdActions::invalidateHistory();
    }

    CaretReadout::CaretReadout(const CreateParams& params, TextBox& box, FixedWidth width,
        std::function<Text(std::wstring)> format)
        :
        LabelWithTextLayout{
            params, format(TextLineColumn{}.readout()), width, WordWrap::No, Padding{ 8.0f, 0.0f },
            HorizontalTextAnchor::Left, VerticalTextAnchor::Center
        },
        m_move{ box.bindCaretReadout([this, format = std::move(format)](std::wstring reading) {
            setDisplayText(format(std::move(reading)), InvalidationScope::Paint);
        }) }
    {
    }
}
