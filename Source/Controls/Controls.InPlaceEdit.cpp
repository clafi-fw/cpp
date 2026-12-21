module ClaFi.Controls.InPlaceEdit;

import ClaFi.Icons.MessageIcons;

import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.DropList;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Panel;

import ClaFi.Core.Foundation;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Props;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        // The items whose typed names begin with what is typed. See Controls#suggestionlist
        class TextItemSuggestionProvider : public EditSuggestionProvider
        {
        public:
            explicit TextItemSuggestionProvider(const TextItems&);
        public:
            [[nodiscard]] DropListItems suggest(std::wstring_view typed) override;
            [[nodiscard]] std::wstring replacementText(std::size_t itemIndex) override;
        private:
            const TextItems& m_items;
            std::vector<std::wstring> m_names{};   // what each item is matched by, settled once
            std::vector<std::size_t> m_filteredItemIndices{};
        };

        TextItemSuggestionProvider::TextItemSuggestionProvider(const TextItems& items)
            :
            m_items{ items }
        {
            for (const TextItem& item : m_items)
                m_names.push_back(itemInputText(item));
        }

        // A line shows the item's own text, or its placeholder muted while it has none - what a
        // combo box face shows for it, without what a face adds.
        DropListItems TextItemSuggestionProvider::suggest(const std::wstring_view typed)
        {
            m_filteredItemIndices.clear();
            DropListItems items;
            for (std::size_t i = 0; i != m_names.size(); ++i)
            {
                if (!startsWithIgnoringCase(m_names[i], typed))
                    continue;
                const TextItem& item = m_items[i];
                Text text;
                if (item.text().empty())
                    text << ColoredText{ InkGrade::Muted, item.placeholderText() };
                else
                    text << item.text();
                m_filteredItemIndices.push_back(i);
                items.push_back({ .text = std::move(text) });
            }
            return items;
        }

        std::wstring TextItemSuggestionProvider::replacementText(const std::size_t itemIndex)
        {
            return itemInputText(m_items[m_filteredItemIndices[itemIndex]]);
        }
    }

    EditFinishedEvent::EditFinishedEvent(const EditResult result)
        :
        result{ result }
    {
    }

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

    void styleInputField(RichControl& field)
    {
        const ControlMetrics& button = field.styleMetrics(field.indices().button);
        field.setStyle(Elements::Section);
        field.setBorder(button.border);
        field.setRadius(button.radius);
        field.setPadding(button.padding);
    }

    bool consumePromptReturn(KeyDownEvent& event, std::initializer_list<const Control*> fields)
    {
        if (event.handled || event.key != Keys::Return || event.modifiers.shift)
            return false;
        event.handled = std::ranges::any_of(fields, [](const Control* field) {
            return field && field->isFocused();
        });
        return event.handled;
    }

    // PromptBox

    FloatPoint PromptBox::textOriginInForm() const
    {
        return textBounds(formContext(), boundsInForm()).topLeft();
    }

    void PromptBox::setErrorMessage(std::wstring_view value)
    {
        m_errorMessage = value;
    }

    void PromptBox::showErrorMessage()
    {
        if (m_errorMessage.empty())
            return;
        // Raised rather than waited for. A message is shown at once and goes as any tooltip goes,
        // which is what puts the reason in front of a user who is looking at the keyboard;
        // nestedAdjustTooltip below is what answers every hover after that, for as long as the
        // value is still refused.
        ContextMessage::show(*this, Icons::messageText(MessageIcon::Error, m_errorMessage));
    }

    void PromptBox::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_errorMessage.empty())
        {
            TextBox::nestedAdjustTooltip(event);
            return;
        }
        // A refusal stands in front of anything else this box would say, and it is placed under
        // the box rather than at the pointer: it answers what was **typed**, and the user reaching
        // for Enter has left the pointer wherever it happened to be.
        event.text << Icons::messageText(MessageIcon::Error, m_errorMessage);
        event.placement = FormPlacement::BottomLeft;
        event.anchorRect = boundsInForm();
    }

    void PromptBox::nestedKeyDown(KeyDownEvent& event)
    {
        // Any press at all answers a refusal - reading it is what makes it stale, and the user
        // is now doing something about it. This runs before the root sees the key, so a Return
        // that is refused again puts the reason back up afterwards.
        clearErrorMessage();
        m_receivedKeyDown = true;
        if (event.key == Keys::Return)
            m_acceptNextLineBreak = event.modifiers.shift;
        // Leave list navigation to the root before the box moves its caret.
        const bool arrow = event.key == Keys::Up || event.key == Keys::Down;
        const bool page = event.key == Keys::Prior || event.key == Keys::Next;
        const bool dropsList = isDropdownKey(event);
        if (dropsList || ((arrow || page) && isActivePopupTarget()))
            return;
        TextBox::nestedKeyDown(event);
    }

    void PromptBox::nestedPressDown(PressDownEvent& event)
    {
        // Clicking into the box to correct the value answers the refusal as much as typing
        // does. The tooltip window is hidden by the form's own mouse handling; what has to go
        // here is the box's memory of it, or every later hover reads the stale reason back.
        clearErrorMessage();
        TextBox::nestedPressDown(event);
    }

    void PromptBox::charPress(CharPressEvent& event)
    {
        // The press that opened this box's window has its character queued behind it, and the
        // window's own loop delivers it here. It is not the box's: a Space that opened an editor
        // would replace the value with a space.
        if (!m_receivedKeyDown)
            return;
        if (event.character() == Keys::Return)
        {
            if (!m_acceptNextLineBreak)
                return;
            m_acceptNextLineBreak = false;
        }
        TextBox::charPress(event);
    }

    void PromptBox::clearErrorMessage()
    {
        if (m_errorMessage.empty())
            return;
        m_errorMessage.clear();
        Tooltip::stopAndHide();
    }

    bool SingleLinePrompt::isValidSingleLine(const std::wstring_view value)
    {
        return value.find_first_of(L"\r\n\0", 0, 3) == value.npos;
    }

    bool SingleLinePrompt::validateAndShowError(const std::wstring_view value,
        const std::wstring_view refusal)
    {
        if (isValidSingleLine(value))
        {
            return true;
        }
        showSingleLineError(refusal);
        return false;
    }

    bool SingleLinePrompt::tryReplaceValue(const std::wstring_view value)
    {
        if (!validateAndShowError(value))
        {
            return false;
        }
        replaceAllText(value);
        return true;
    }

    void SingleLinePrompt::showSingleLineError(const std::wstring_view refusal)
    {
        setErrorMessage(refusal.empty() ? L"Enter the value on one line." : refusal);
        showErrorMessage();
    }

    void SingleLinePrompt::charPress(CharPressEvent& event)
    {
        if (event.character() != Keys::Return && event.character() != L'\n' && event.character() != 0)
        {
            PromptBox::charPress(event);
        }
    }

    bool SingleLinePrompt::acceptPaste(const Text& value)
    {
        return validateAndShowError(value.plainText());
    }

    void SuggestionPrompt::showAllSuggestions()
    {
        if (readOnly() == ReadOnly::No)
            showSuggestions(SuggestionRequest::All);
    }

    const Control& SuggestionPrompt::suggestionAnchor() const
    {
        if (isHostedAsBody())
            return *parent();
        return *this;
    }

    void SuggestionPrompt::textEdited()
    {
        SingleLinePrompt::textEdited();
        const TextRange selected = selection();
        if (readOnly() == ReadOnly::No && !selected.length
            && selected.start == text().plainText().size())
            showSuggestions(SuggestionRequest::Typed);
        else
            m_suggestionList.hide();
    }

    void SuggestionPrompt::focusChanged()
    {
        SingleLinePrompt::focusChanged();
        if (!isFocused())
            m_suggestionList.hide();
    }

    void SuggestionPrompt::nestedKeyDown(KeyDownEvent& event)
    {
        if (readOnly() == ReadOnly::No)
        {
            m_suggestionList.handleKeyDown(event);
            if (event.handled)
                return;
            if (event.key == Keys::Down)
            {
                showAllSuggestions();
                event.handled = m_suggestionList.isOpen() || consumeDownWhenNoSuggestions();
                if (event.handled)
                    return;
            }
            else if (event.key == Keys::Return)
                m_suggestionList.hide();
        }
        SingleLinePrompt::nestedKeyDown(event);
    }

    void SuggestionPrompt::showSuggestions(const SuggestionRequest request)
    {
        PromptSuggestions matches = suggestions(text().plainText(), request);
        m_suggestionList.show(std::move(matches.items), matches.highlightedIndex,
            FormPlacement::BottomLeft, suggestionAnchor());
    }

    void SuggestionPrompt::applySuggestion(const std::size_t itemIndex)
    {
        if (readOnly() == ReadOnly::Yes)
            return;
        if (const auto value = suggestionReplacementText(itemIndex))
        {
            tryReplaceValue(*value);
        }
    }

    // InPlaceEditRoot

    InPlaceEditRoot::InPlaceEditRoot(const CreateParams& params)
        :
        Base{
            params,
            // **Nothing on the frame but the box.** The panel is a holder, not a border: it takes
            // no inset of its own, so the box reaches every edge of the window.
            HostProps{
                Elements::Menu,
                Padding{ 0.0f },
                Border{ Thickness::None },
                // The box inside takes the focus; the holder around it is reachable by the
                // pointer and is not a focus scope of its own.
                ClickTarget::Self,
                MouseFocus::Keep
            },
            // **The padding and the border are the box's**, and they are the window's: the ring a
            // focused text box draws sits on its own edge, so with the inset here it falls
            // **outside** the text rather than through the selection - and that same ring is then
            // the window's edge, which is what says at a glance that this is an editor and not the
            // control it covers.
            BodyProps{
                Elements::Section,
                Border{ params.styleMetrics(params.indices().menu).border },
                Padding{ params.styleMetrics(params.indices().menu).padding },
                Radius{ params.styleMetrics(params.indices().menu).radius }
            }
        }
    {
    }

    void InPlaceEditRoot::setTarget(const EditTarget& target, const Text& source, AcceptEditFunc accept)
    {
        m_acceptEditHandler = std::move(accept);
        m_submitUnchanged = target.submitUnchanged;

        PromptBox& box = body();
        box.setHorizontalTextAnchor(target.textAnchor);
        box.setTextFormat(target.textFormat ? *target.textFormat : TextFormat{});
        box.setReadOnly(target.readOnly);

        // **A reader has nothing to complete**, and an editor with nothing listed has no list.
        // Built before the value is written below: the keys that opened the editor are its first
        // edit, and that edit is what first asks for the list.
        const bool hasSuggestionItems = target.suggestions && !target.suggestions->empty();
        const bool enableSuggestions = target.readOnly == ReadOnly::No
            && (target.suggestionProvider || hasSuggestionItems);
        if (enableSuggestions)
        {
            m_suggestionProvider = target.suggestionProvider;
            if (!m_suggestionProvider)
            {
                m_ownedSuggestionProvider = std::make_unique<TextItemSuggestionProvider>(
                    *target.suggestions);
                m_suggestionProvider = m_ownedSuggestionProvider.get();
            }
            // The list can fill the screen. Up from the first row returns to the typed text.
            m_suggestionList.emplace(box, [this](const DropListPick& picked) {
                applySuggestion(picked.itemIndex);
            }, DropListOptions{
                .maxVisibleRows = 0.0f,
                .clearance = 1.0f,
                .upFromFirst = UpFromFirst::ClearHighlight
            });
            m_textEditConnection = box.onTextEdit([this](TextEditEvent&){
                m_suggestionRefreshRequest.post(form(), [this] { updateSuggestions(); });
            });
        }

        // The target rects are in pixels. The box metrics are in design units.
        // Both rects describe **text**, and these are the **box's** sizes - the box is bigger than
        // its text by the inset it carries, so that inset is added back. The **position** needs no
        // such correction: textOrigin() reads the box's text rect out of the finished layout, so it
        // already counts whatever the box puts between its edge and its first glyph.
        const Padding boxInset = box.padding();

        // **Never smaller than the text it covers, in either axis.** The covered rect is a floor
        // and the text grows the box from there. Each axis floors it for its own reason:
        //
        // width  - the placement lands the box's text rect on the target's, and it can only land
        //          the two anchors together while the two rects are the same width.
        // height - **only the new text is visible in edit mode**, and the editor is what hides the
        //          old one. A box that shrank to what has been typed would let the rest of a
        //          wrapped caption show out from under it. The blank under a short line is not
        //          waste - it is the cover.
        const FloatSize textSize = scaler().unScale(target.textRect.dimensions());
        box.setMinSize(MinSize{ textSize + boxInset * 2.0f });
        // Zero says the caller states no limit on that axis, and the monitor the placement
        // clamps to is then the only bound left.
        box.setMaxSize({
            target.maxTextSize.x > 0.0f
                ? scaler().unScale(target.maxTextSize.x) + boxInset.x * 2.0f : k_maxFloat,
            target.maxTextSize.y > 0.0f
                ? scaler().unScale(target.maxTextSize.y) + boxInset.y * 2.0f : k_maxFloat
        });

        box.text() = source;
        if (target.typed.empty())
            box.selectAll();
        else
            box.replaceAllText(target.typed);
    }

    bool InPlaceEditRoot::trySubmitEdit()
    {
        if (m_editFinished)
            return true;
        // **The control the sink was built to write to may be gone.** The editor pumps messages for
        // as long as the user wants it up, and a list rebuilt behind it takes its items with it.
        // The form clears a dead control out of its popup's target - see FormBase::forgetControl
        // - and this popup's target **is** that control, so a target still here is a control still
        // here. It is set at every point a sink is offered the text and nulled only afterwards.
        //
        // Nothing to write to means nothing to refuse either: the edit is simply over. This is
        // what lets a sink capture the control it belongs to and use it without a guard of its
        // own - see WithInPlaceEdit.
        //
        // **A read-only box has nothing to offer**: what it holds is the value the caller handed
        // in, and asking a sink to take its own value back invites a refusal the user cannot
        // answer, since nothing in the box can be corrected. Enter and a click away would then both
        // be vetoed and only Escape would close the reader.
        if (!m_acceptEditHandler || body().readOnly() == ReadOnly::Yes || !form().popupTarget())
        {
            m_editFinished = true;
            m_result = EditResult::Accepted;
            return true;
        }

        // Undoing every edit also leaves the original value untouched.
        if (!m_submitUnchanged && !body().canUndo())
        {
            m_editFinished = true;
            m_result = EditResult::Canceled;
            return true;
        }

        AcceptEditEvent event{ body(), body().text() };
        m_submissionAttempted = true;
        m_acceptEditHandler(event);
        if (event.refused())
        {
            m_result = EditResult::Refused;
            body().setErrorMessage(event.reason());
            return false;
        }
        m_editFinished = true;
        m_result = EditResult::Accepted;
        return true;
    }

    void InPlaceEditRoot::submitEditIfNotAttempted()
    {
        if (m_submissionAttempted)
            return;
        trySubmitEdit();
    }

    void InPlaceEditRoot::applySuggestion(const std::size_t itemIndex)
    {
        body().replaceAllText(m_suggestionProvider->replacementText(itemIndex));
        // The edit goes on from what was picked, and the list follows it as it follows any edit.
        if (!m_suggestionProvider->submitOnPick())
            return;
        // Down before the offer, and after the edit that would have asked for it again: the
        // reason a refusal shows goes under the box, where the list stands.
        hideSuggestions();
        acceptText();
    }

    FloatPoint InPlaceEditRoot::textOrigin() const
    {
        // The box answers in the form's coordinates, which start at the surface's top left. A
        // text origin is measured from this root's, which is the window's geometry - the two
        // stand a frame margin apart.
        return toControl(body().textOriginInForm());
    }

    // **The editor owns the pointer for as long as it is up.** Nothing behind it can be reached
    // without going through readyToClose, so where the pointer happens to be says nothing about
    // where the user is: the box is what they are on, and it reads that way whatever they point
    // at. Both halves of the focus ring follow from that, and both are stated here rather than
    // in the painting, because what is being said is about the **state** - see the ring's two terms
    // in Any Non-Window's default rules.
    //
    // hot     - what keeps the ring drawn **live** rather than in the inactive gray. That is a
    //           question the input device decides for every other control, and here there is
    //           nothing for it to decide.
    // current - what says there is a ring at all. The keys' focus is current and the mouse's is
    //           not, so a box focused after a mouse press would wear none; a container's current
    //           item is current whichever device, and this box is the one item of this container.
    //
    // Only this box. A text box anywhere else answers for itself the ordinary way.
    void InPlaceEditRoot::adjustNestedControlVisualState(const Control& child, VisualState& state) const
    {
        if (&child != &body())
            return;
        state.hot = true;
        state.current = true;
    }

    void InPlaceEditRoot::nestedKeyDown(KeyDownEvent& event)
    {
        const bool lineBreak = event.key == Keys::Return && event.modifiers.shift;
        if (m_suggestionList && !lineBreak)
        {
            if (isDropdownKey(event))
            {
                event.handled = true;
                showAllSuggestions();
                return;
            }
            if (event.key == Keys::Escape || event.key == Keys::Tab)
                m_suggestionRefreshRequest.cancel();
            m_suggestionList->handleKeyDown(event);
            if (event.handled)
                return;
        }

        if (event.key == Keys::Return && !lineBreak)
        {
            // With no row current, Return offers the text as typed.
            event.handled = true;
            hideSuggestions();
            acceptText();
            return;
        }
        if (event.key == Keys::Escape)
        {
            // The first Escape closes an open list. Only a press with the list down cancels.
            event.handled = true;
            m_editFinished = true;
            m_result = EditResult::Canceled;
            form().close();
            return;
        }
        Base::nestedKeyDown(event);
    }

    void InPlaceEditRoot::acceptText()
    {
        if (trySubmitEdit())
        {
            form().close();
            return;
        }
        // Refused, so the editor stays and the reason goes over it. This is the one
        // ending that can be vetoed - the window is still here to argue in.
        body().showErrorMessage();
    }

    void InPlaceEditRoot::updateSuggestions()
    {
        // What the sink is offered, matched the way the sink matches it - see
        // ComboBox::acceptEditorText. Nothing typed lists nothing; the whole list is asked for
        // by the keys that drop it.
        std::wstring typed = textWithoutInlineObjects(body().text());
        trim(typed);
        if (typed.empty())
        {
            hideSuggestions();
            return;
        }
        showSuggestions(typed);
    }

    void InPlaceEditRoot::showAllSuggestions()
    {
        // A pending update would narrow the list just opened in full.
        m_suggestionRefreshRequest.cancel();
        showSuggestions({});
    }

    // Under the box and at least as wide, both read now rather than once, since the box grows
    // with what is typed; none current.
    void InPlaceEditRoot::showSuggestions(const std::wstring_view typed)
    {
        m_suggestionList->show(m_suggestionProvider->suggest(typed), std::nullopt,
            FormPlacement::BottomLeft, body());
    }

    void InPlaceEditRoot::hideSuggestions()
    {
        m_suggestionRefreshRequest.cancel();
        if (m_suggestionList.has_value())
            m_suggestionList->hide();
    }

    // InPlaceEditForm

    InPlaceEditForm::InPlaceEditForm(const EditTarget& target, const Text& source, AcceptEditFunc accept)
        :
        Form{
            target.control.appContext(),
            WindowRole::Menu,
            &target.control
        }
    {
        // The window grows with what is typed into it rather than clipping it.
        setAutoFit(AutoFit::Yes);
        content().setTarget(target, source, std::move(accept));
    }

    bool InPlaceEditForm::readyToClose()
    {
        if (content().trySubmitEdit())
            return true;
        // The value is refused, so the click that would have dismissed the editor leaves it
        // standing with the reason over it. This is what makes clicking away as vetoable as
        // Enter, and it is the whole of "an edit is never lost to a value nothing would take".
        content().showErrorMessage();
        return false;
    }

    bool InPlaceEditForm::keepsPopupOpenForClick(const Control& control) const
    {
        return Action::keepsInPlaceEdit(control);
    }

    // InPlaceEdit

    EditResult InPlaceEdit::run(const EditTarget& target, const Text& source, AcceptEditFunc accept)
    {
        InPlaceEditForm editor{ target, source, std::move(accept) };
        // OverText is placed by the text rather than by the box, so what it is given is where
        // the text being replaced is drawn - see FormControlBase::textOrigin.
        editor.setPlacement(FormPlacement::OverText, target.textRect);
        s_target = &target.control;
        editor.execute();
        // **Cleared as the window goes**, not as this call returns: the tidy-up offer below runs a
        // sink with nothing on screen, and a sink is free to ask for an editor of its own.
        s_target = nullptr;

        // The endings **nobody drove** end here, and only here: a loop that stopped underneath the
        // editor, an owner form that went away. Everything the user actually did - Enter, a
        // click outside, Escape - has already had its answer, and an answer is not asked for
        // again.
        editor.submitEditIfNotAttempted();
        return editor.result();
    }
}
