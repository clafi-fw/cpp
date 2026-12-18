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
        class ItemsSuggester : public Suggester
        {
        public:
            explicit ItemsSuggester(const TextItems&);
        public:
            [[nodiscard]] DropListLines suggest(std::wstring_view typed) override;
            [[nodiscard]] std::wstring pick(std::size_t line) override;
        private:
            const TextItems& m_items;
            std::vector<std::wstring> m_names{};   // what each item is matched by, settled once
            std::vector<std::size_t> m_listed{};   // the item each line stands for
        };

        ItemsSuggester::ItemsSuggester(const TextItems& items)
            :
            m_items{ items }
        {
            for (const TextItem& item : m_items)
                m_names.push_back(typedName(item));
        }

        // A line shows the item's own text, or its placeholder muted while it has none - what a
        // combo box face shows for it, without what a face adds.
        DropListLines ItemsSuggester::suggest(const std::wstring_view typed)
        {
            m_listed.clear();
            DropListLines lines;
            for (std::size_t i = 0; i != m_names.size(); ++i)
            {
                if (!startsWithFolded(m_names[i], typed))
                    continue;
                const TextItem& item = m_items[i];
                Text text;
                if (item.text().empty())
                    text << ColoredText{ InkGrade::Muted, item.placeHolderText() };
                else
                    text << item.text();
                m_listed.push_back(i);
                lines.push_back({ .text = std::move(text) });
            }
            return lines;
        }

        std::wstring ItemsSuggester::pick(const std::size_t line)
        {
            return typedName(m_items[m_listed[line]]);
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

    bool takePromptReturn(KeyDownEvent& event, std::initializer_list<const Control*> fields)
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

    void PromptBox::setRefusal(std::wstring_view value)
    {
        m_refusal = value;
    }

    void PromptBox::showRefusal()
    {
        if (m_refusal.empty())
            return;
        // Raised rather than waited for. A message is shown at once and goes as any tooltip goes,
        // which is what puts the reason in front of a user who is looking at the keyboard;
        // nestedAdjustTooltip below is what answers every hover after that, for as long as the
        // value is still refused.
        ContextMessage::show(*this, Icons::messageText(MessageIcon::Error, m_refusal));
    }

    void PromptBox::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_refusal.empty())
        {
            TextBox::nestedAdjustTooltip(event);
            return;
        }
        // A refusal stands in front of anything else this box would say, and it is placed under
        // the box rather than at the pointer: it answers what was **typed**, and the user reaching
        // for Enter has left the pointer wherever it happened to be.
        event.text << Icons::messageText(MessageIcon::Error, m_refusal);
        event.placement = FormPlacement::BottomLeft;
        event.anchorRect = boundsInForm();
    }

    void PromptBox::nestedKeyDown(KeyDownEvent& event)
    {
        // Any press at all answers a refusal - reading it is what makes it stale, and the user
        // is now doing something about it. This runs before the root sees the key, so a Return
        // that is refused again puts the reason back up afterwards.
        clearRefusal();
        m_sawPress = true;
        if (event.key == Keys::Return)
            m_takeLineBreak = event.modifiers.shift;
        // Leave list navigation to the root before the box moves its caret.
        const bool arrow = event.key == Keys::Up || event.key == Keys::Down;
        const bool page = event.key == Keys::Prior || event.key == Keys::Next;
        const bool dropsList = isDropdownKey(event);
        if (dropsList || ((arrow || page) && isDroppedDown()))
            return;
        TextBox::nestedKeyDown(event);
    }

    void PromptBox::nestedPressDown(PressDownEvent& event)
    {
        // Clicking into the box to correct the value answers the refusal as much as typing
        // does. The tooltip window is hidden by the form's own mouse handling; what has to go
        // here is the box's memory of it, or every later hover reads the stale reason back.
        clearRefusal();
        TextBox::nestedPressDown(event);
    }

    void PromptBox::charPress(CharPressEvent& event)
    {
        // The press that opened this box's window has its character queued behind it, and the
        // window's own loop delivers it here. It is not the box's: a Space that opened an editor
        // would replace the value with a space.
        if (!m_sawPress)
            return;
        if (event.character() == Keys::Return)
        {
            if (!m_takeLineBreak)
                return;
            m_takeLineBreak = false;
        }
        TextBox::charPress(event);
    }

    void PromptBox::clearRefusal()
    {
        if (m_refusal.empty())
            return;
        m_refusal.clear();
        Tooltip::stopAndHide();
    }

    bool SingleLinePrompt::accepts(const std::wstring_view value)
    {
        return value.find_first_of(L"\r\n\0", 0, 3) == value.npos;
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
        if (accepts(value.plainText()))
        {
            return true;
        }
        setRefusal(L"Enter the value on one line.");
        showRefusal();
        return false;
    }

    void SuggestionPrompt::dropSuggestions()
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
            m_list.hide();
    }

    void SuggestionPrompt::focusChanged()
    {
        SingleLinePrompt::focusChanged();
        if (!isFocused())
            m_list.hide();
    }

    void SuggestionPrompt::nestedKeyDown(KeyDownEvent& event)
    {
        if (readOnly() == ReadOnly::No)
        {
            m_list.handleKeyDown(event);
            if (event.handled)
                return;
            if (event.key == Keys::Down)
            {
                dropSuggestions();
                event.handled = m_list.shown() || consumeEmptyDown();
                if (event.handled)
                    return;
            }
            else if (event.key == Keys::Return)
                m_list.hide();
        }
        SingleLinePrompt::nestedKeyDown(event);
    }

    void SuggestionPrompt::showSuggestions(const SuggestionRequest request)
    {
        PromptMatches matches = suggestions(text().plainText(), request);
        m_list.show(std::move(matches.lines), matches.current, FormPlacement::BottomLeft,
            suggestionAnchor());
    }

    void SuggestionPrompt::takeSuggestion(const std::size_t line)
    {
        if (readOnly() == ReadOnly::Yes)
            return;
        if (const auto value = suggestionValue(line))
            replaceAllText(*value);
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
        // Connected here rather than given to the timer as a construction property: MSVC rejects
        // a this-capturing lambda in a default member initializer.
        m_suggestionsRequest.onTick([this](TimerEvent&){
            updateSuggestions();
        });
    }

    void InPlaceEditRoot::setTarget(const EditTarget& target, const Text& source, AcceptEditFunc accept)
    {
        m_accept = std::move(accept);
        m_offerUnchanged = target.offerUnchanged;

        PromptBox& box = body();
        box.setHorizontalTextAnchor(target.textAnchor);
        box.setTextFormat(target.textFormat ? *target.textFormat : TextFormat{});
        box.setReadOnly(target.readOnly);

        // **A reader has nothing to complete**, and an editor with nothing listed has no list.
        // Built before the value is written below: the keys that opened the editor are its first
        // edit, and that edit is what first asks for the list.
        const bool listsItems = target.suggestions && !target.suggestions->empty();
        const bool lists = target.readOnly == ReadOnly::No && (target.suggester || listsItems);
        if (lists)
        {
            m_suggester = target.suggester;
            if (!m_suggester)
            {
                m_itemsSuggester = std::make_unique<ItemsSuggester>(*target.suggestions);
                m_suggester = m_itemsSuggester.get();
            }
            // The list can fill the screen. Up from the first row returns to the typed text.
            m_list.emplace(box, [this](const DropListPick& picked) {
                takeSuggestion(picked.line);
            }, DropListOptions{
                .shownLines = 0.0f,
                .clearance = 1.0f,
                .upFromFirst = UpFromFirst::Leaves
            });
            m_textEdit = box.onTextEdit([this](TextEditEvent&){
                m_suggestionsRequest.start(MilliSeconds{ 0u });
            });
            m_aligned = form().onAligned([this](FormAlignedEvent&){
                if (std::exchange(m_suggestionsWaitOnAlign, false))
                    m_suggestionsRequest.start(MilliSeconds{ 0u });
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
        box.setMinSize(
            scaler().unScale(target.textRect.width()) + boxInset.x * 2.0f,
            scaler().unScale(target.textRect.height()) + boxInset.y * 2.0f);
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

    bool InPlaceEditRoot::offerText()
    {
        if (m_settled)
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
        if (!m_accept || body().readOnly() == ReadOnly::Yes || !form().popupTarget())
        {
            m_settled = true;
            m_result = EditResult::Accepted;
            return true;
        }

        // Undoing every edit also leaves the original value untouched.
        if (!m_offerUnchanged && !body().canUndo())
        {
            m_settled = true;
            m_result = EditResult::Canceled;
            return true;
        }

        AcceptEditEvent event{ body(), body().text() };
        m_asked = true;
        m_accept(event);
        if (event.refused())
        {
            m_result = EditResult::Refused;
            body().setRefusal(event.reason());
            return false;
        }
        m_settled = true;
        m_result = EditResult::Accepted;
        return true;
    }

    void InPlaceEditRoot::offerTextIfUnasked()
    {
        if (m_asked)
            return;
        offerText();
    }

    void InPlaceEditRoot::takeSuggestion(const std::size_t line)
    {
        body().replaceAllText(m_suggester->pick(line));
        // The edit goes on from what was picked, and the list follows it as it follows any edit.
        if (!m_suggester->pickAccepts())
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
        return body().textOriginInForm() - boundsInForm().topLeft();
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
        if (m_list && !lineBreak)
        {
            if (isDropdownKey(event))
            {
                event.handled = true;
                showAllSuggestions();
                return;
            }
            if (event.key == Keys::Escape || event.key == Keys::Tab)
                cancelSuggestionRequest();
            m_list->handleKeyDown(event);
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
            m_settled = true;
            m_result = EditResult::Canceled;
            form().close();
            return;
        }
        Base::nestedKeyDown(event);
    }

    void InPlaceEditRoot::acceptText()
    {
        if (offerText())
        {
            form().close();
            return;
        }
        // Refused, so the editor stays and the reason goes over it. This is the one
        // ending that can be vetoed - the window is still here to argue in.
        body().showRefusal();
    }

    // A pending update could reopen a dismissed list or narrow one just opened in full.
    void InPlaceEditRoot::cancelSuggestionRequest()
    {
        m_suggestionsRequest.stop();
        m_suggestionsWaitOnAlign = false;
    }

    void InPlaceEditRoot::updateSuggestions()
    {
        // **The list stands on a box that has been laid out.** A request can arrive ahead of the
        // pass that lays the edit out - a platform that paints when the compositor asks rather than
        // when the queue empties delivers a 0 ms tick first - and a list placed then stands on
        // where the box was. Asked for again from the pass that settles the form.
        if (!form().contentAligned())
        {
            m_suggestionsWaitOnAlign = true;
            return;
        }

        // What the sink is offered, matched the way the sink matches it - see
        // ComboBox::acceptEditorText. Nothing typed lists nothing; the whole list is asked for
        // by the keys that drop it.
        std::wstring typed = typedForm(body().text());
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
        cancelSuggestionRequest();
        showSuggestions({});
    }

    // Under the box and at least as wide, both read now rather than once, since the box grows
    // with what is typed; none current.
    void InPlaceEditRoot::showSuggestions(const std::wstring_view typed)
    {
        m_list->show(m_suggester->suggest(typed), std::nullopt, FormPlacement::BottomLeft, body());
    }

    void InPlaceEditRoot::hideSuggestions()
    {
        cancelSuggestionRequest();
        if (m_list.has_value())
            m_list->hide();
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
        if (content().offerText())
            return true;
        // The value is refused, so the click that would have dismissed the editor leaves it
        // standing with the reason over it. This is what makes clicking away as vetoable as
        // Enter, and it is the whole of "an edit is never lost to a value nothing would take".
        content().showRefusal();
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
        editor.offerTextIfUnasked();
        return editor.result();
    }
}
