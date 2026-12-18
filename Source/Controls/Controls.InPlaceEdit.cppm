export module ClaFi.Controls.InPlaceEdit;

import ClaFi.Controls.DropList;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Panel;

import ClaFi.StdActions;

import ClaFi.Core.Foundation;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;
import ClaFi.Core.Context.FormContext;

namespace ClaFi::Controls
{
    /// @brief How an in-place edit ended.
    export enum class EditResult
    {
        Accepted,   // the sink was offered the text and did not refuse it
        Refused,    // the sink was offered the text and would not have it
        Canceled   // Escape, or an untouched value the target did not ask for
    };

    // The final result after the editor closes. See Controls
    export class EditFinishedEvent : public Event
    {
    public:
        explicit EditFinishedEvent(EditResult);
    public:
        const EditResult result;
    };

    // The text the user is committing, and the sink's answer to it. See Controls
    export class AcceptEditEvent : public Event
    {
    public:
        AcceptEditEvent(Control& askedBy, const Text&);
        /// The control that asked for this text to be taken - the answer that was pressed, or
        /// the box a Return was pressed in. **A sink with a question of its own owns it by this**,
        /// so the question stands on top of the editor with the value still on screen behind it.
        Control& askedBy;
        const Text& text;
        /// Refuses the text and says why, in a sentence the user reads.
        void refuse(std::wstring_view why);
        /// Refuses it with nothing to say, for a sink that has **already** had its say: one that
        /// put a question of its own to the user and was told no. A reason there would only repeat
        /// what they have just answered.
        void refuse();
        [[nodiscard]] bool refused() const { return m_refused; }
        [[nodiscard]] const std::wstring& reason() const { return m_reason; }
    private:
        // Its own answer rather than whether there is a reason: a refusal with nothing to say is
        // still a refusal, and it is the one a sink that has already asked gives.
        bool m_refused{ false };
        std::wstring m_reason{};
    };

    export using AcceptEditFunc = std::function<void(AcceptEditEvent&)>;

    // Supplies suggestions and the text inserted on selection. See Controls#suggestionlist
    export class Suggester
    {
    public:
        virtual ~Suggester() = default;
        // The lines for this text, none taking the list down; empty text asks for every line.
        [[nodiscard]] virtual DropListLines suggest(std::wstring_view typed) = 0;
        // What the box reads once the line is picked.
        [[nodiscard]] virtual std::wstring pick(std::size_t line) = 0;
        // Whether a pick ends the edit with what it put in the box.
        [[nodiscard]] virtual bool pickAccepts() const { return true; }
    };

    // What an in-place editor is placed over, and how far it may grow. See Controls
    export struct EditTarget
    {
        Control& control;
        // Where the text being replaced is drawn, in the coordinates of the form the control
        // stands in - the space a placement rect is stated in, which is where this one goes.
        FloatRect textRect;
        HorizontalTextAnchor textAnchor{ HorizontalTextAnchor::None };
        // How far the editor may grow, measured on the **text** and not on the window: the frame
        // the editor draws around it is added on top, which is the padding correction a caller
        // stating its own control's MaxSize would otherwise have to make twice. Zero on an axis
        // means the caller sets no limit there and the monitor is the only bound left.
        //
        // **A control whose text wraps passes its own width here** - which is textRect's
        // width, since that rect is where the text is laid out. Floor and ceiling are then one
        // number, the editor wraps exactly as the covered text does, and only the height grows.
        // Leaving it open instead pulls a wrapped caption into a single long line the moment the
        // editor opens, which is the covered text **moving** rather than being covered.
        //
        // A control whose text does not wrap - a grid cell, which trims - wants the opposite: a
        // ceiling wider than the covered rect is how a value too long for its column is finally
        // seen whole.
        FloatPoint maxTextSize{};
        // Whether the box may be typed into. **A read-only editor is a reader**: it is how a value
        // too long for the place it is shown in is finally seen whole, selected and copied, and
        // it refuses every change to what it holds. Its text is the one handed in here, so the
        // sink is never offered it - see InPlaceEditRoot::offerText.
        ReadOnly readOnly{ ReadOnly::No };
        // What the user typed to open the editor. It replaces the value, which opens selected
        // whole, so the keys that asked for the editor are the first keys of the edit.
        std::wstring_view typed{};
        // What the editor completes from, **named** rather than copied. See Controls#suggestionlist
        const TextItems* suggestions{ nullptr };
        // What the editor completes from as the text changes, where a list does not say it.
        Suggester* suggester{ nullptr };
        // What the covered text is laid out over, or none. The editor lays its own out the same.
        const TextFormat* textFormat{ nullptr };
        // Offer the initial value even without typing, for example when naming a new item.
        bool offerUnchanged{ false };
    };

    export void styleInputField(RichControl& field);
    // Claim Return without Shift in one of the specified fields.
    export [[nodiscard]] bool takePromptReturn(KeyDownEvent&,
        std::initializer_list<const Control*> fields);

    // A text box that can refuse the value typed into it and say why. See Controls
    export class PromptBox : public TextBox
    {
    public:
        using TextBox::TextBox;
        // Where the first glyph is drawn, in the form's coordinates. Read out of the layout the
        // box was given rather than assembled from paddings, so an inset added anywhere between
        // the box's edge and its text is already counted.
        [[nodiscard]] FloatPoint textOriginInForm() const;
        // Records why the value was not taken. Recorded apart from being shown because the two
        // have different audiences: an ending that closes the window records a reason nobody
        // will ever see, and asking the sink twice to get one is not free.
        void setRefusal(std::wstring_view);
        // Puts the recorded reason on screen under the box at once, without waiting to be
        // hovered for. Nothing to show is not an error.
        void showRefusal();
    protected:
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void charPress(CharPressEvent&) override;
    private:
        void clearRefusal();
    private:
        // Whether the line break of the press being answered belongs in the text. **The character
        // of a press is queued before the press is answered**, so a Return the form takes for
        // itself would still break the line here. The press settles this and the character reads
        // it: Shift+Return is the box's, a plain Return is the form's.
        bool m_takeLineBreak{ false };
        bool m_sawPress{ false }; // whether a key press has reached the box yet
        // Empty while nothing has been refused. It is the whole of that state - what is shown,
        // and whether anything is.
        std::wstring m_refusal{};
    };

    // A one-line field. See Controls
    export class SingleLinePrompt : public PromptBox
    {
    public:
        template<typename... Args>
        explicit SingleLinePrompt(const CreateParams& params, Args&&... args);
    public:
        [[nodiscard]] static bool accepts(std::wstring_view value);
    protected:
        void charPress(CharPressEvent&) override;
        [[nodiscard]] bool acceptPaste(const Text&) override;
    };

    // Whether an edit or an explicit request opened the list.
    export enum class SuggestionRequest { Typed, All };

    export struct PromptMatches
    {
        DropListLines lines;
        std::optional<std::size_t> current{};
    };

    // A one-line prompt whose suggestions follow edits at the end of the value.
    export class SuggestionPrompt : public SingleLinePrompt
    {
    public:
        using SingleLinePrompt::SingleLinePrompt;
    public:
        void dropSuggestions();
    protected:
        [[nodiscard]] virtual PromptMatches suggestions(std::wstring_view, SuggestionRequest) = 0;
        [[nodiscard]] virtual std::optional<std::wstring> suggestionValue(std::size_t line) = 0;
        [[nodiscard]] virtual bool consumeEmptyDown() const { return false; }
        [[nodiscard]] virtual const Control& suggestionAnchor() const;
        void textEdited() override;
        void focusChanged() override;
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        void showSuggestions(SuggestionRequest);
        void takeSuggestion(std::size_t line);
    private:
        DropList m_list{
            *this,
            [this](const DropListPick& picked) { takeSuggestion(picked.line); },
            DropListOptions{ .upFromFirst = UpFromFirst::Leaves }
        };
    };

    // The root of an in-place edit form: a frame with one text box in it. The box holds a **copy**
    // of the text being edited - the control underneath keeps showing its own until the sink
    // takes the new one, and keeps it unchanged when nothing does.
    class InPlaceEditRoot : public WithBody<Panel, PromptBox>
    {
    public:
        explicit InPlaceEditRoot(const CreateParams&);
    public:
        [[nodiscard]] EditResult result() const { return m_result; }
        // Shapes the box to the text it covers, fills it with a copy of that text and selects
        // the whole of it, so the first character typed replaces the value the way a rename
        // does.
        void setTarget(const EditTarget&, const Text& source, AcceptEditFunc);
        // Offers the text to the sink, and answers whether the edit is over. Called by the
        // endings the user drives - Enter, and a click outside.
        //
        // **A refusal does not settle**: it leaves an edit still to be corrected or abandoned, so a
        // later ending offers the corrected value again. The reason is recorded on the box
        // rather than shown, because only the caller knows whether there is still an editor to
        // show it over.
        bool offerText();
        // Offers the text only if the sink has never been asked. This is for the endings **nobody**
        // drove - a loop that ended underneath the editor - and it is the one place that must
        // not ask again: a sink is not obliged to be idempotent, and a rename that failed the
        // first time would otherwise get a retry the user never asked for, after they had
        // given up.
        void offerTextIfUnasked();
        // Puts the recorded reason on screen. Called by the endings that leave the editor
        // standing, and by no others.
        void showRefusal() { body().showRefusal(); }
    protected:
        [[nodiscard]] FloatPoint textOrigin() const override;
        void adjustNestedControlVisualState(const Control&, VisualState&) const override;
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        using Base = WithBody<Panel, PromptBox>;
    private:
        // Ends the edit with the text taken, or keeps the window up with the reason over it.
        void acceptText();
        void cancelSuggestionRequest();
        // Lists the items the box's text names, or takes the list down. See Controls#suggestionlist
        void updateSuggestions();
        // Lists every item, whatever is typed - what F4 and Alt+Down ask for.
        void showAllSuggestions();
        // Lists the items the text names, or takes the list down while none is.
        void showSuggestions(std::wstring_view typed);
        void hideSuggestions();
        // Puts what the line picked names in the box and offers it where a pick ends the edit.
        void takeSuggestion(std::size_t line);
    private:
        AcceptEditFunc m_accept{};
        // Canceled until something says otherwise: an edit nobody took is an edit that did not
        // happen.
        EditResult m_result{ EditResult::Canceled };
        // Two separate facts. Settled means the edit is over - taken, or abandoned on Escape.
        // Asked means the sink has answered at least once, either way, which is what stops the
        // tidy-up offer running a sink that has already refused.
        bool m_settled{ false };
        bool m_asked{ false };
        bool m_offerUnchanged{ false };
        // What the list is filled from: the target's own, or one made over the items it named.
        std::unique_ptr<Suggester> m_itemsSuggester{};
        Suggester* m_suggester{ nullptr };
        // The list on the box, shown and hidden as what is typed changes. See Controls#droplist
        std::optional<DropList> m_list{};
        // The list asked for on an edit, answered once the input that made it has been delivered.
        UiTimer m_suggestionsRequest{};
        // Whether a request found the layout unsettled and waits on the pass that settles it.
        bool m_suggestionsWaitOnAlign{ false };
        ScopedEventConnection m_textEdit{};
        ScopedEventConnection m_aligned{};
    };

    // A text box in a window of its own, placed over the text it edits. See Controls
    export class InPlaceEditForm : public Form<InPlaceEditRoot>
    {
    public:
        InPlaceEditForm(const EditTarget&, const Text& source, AcceptEditFunc);
        [[nodiscard]] EditResult result() { return content().result(); }
        // Offers the text to the sink if nothing ever asked it. Called once the window is gone,
        // so a refusal here only records itself - there is nothing left to show it over. See
        // InPlaceEdit::run.
        void offerTextIfUnasked() { content().offerTextIfUnasked(); }
        // Clicking outside is an ending like any other, so it offers the text - and unlike the
        // window going away, it can be refused. A refused value keeps the editor up with the
        // reason over it, which is what stops an edit being lost to a click.
        [[nodiscard]] bool readyToClose() override;
        [[nodiscard]] Control* inPlaceEditor() override { return visible() ? &content().body() : nullptr; }
    protected:
        [[nodiscard]] bool keepsPopupOpenForClick(const Control&) const override;
    };

    // Runs an in-place editor, and says whether one is already on screen.
    export class InPlaceEdit
    {
    public:
        /// @brief Edits a copy of `source` in a box placed over the target's text, and waits for
        /// the user to finish. The value reaches the caller through `accept`, which runs while the
        /// editor is still up and may refuse it.
        ///
        /// @note **Committing is the default.** Enter offers the text, and so does every other way
        /// an edit ends - a click elsewhere, the window going away. Escape is the only thing that
        /// does not, so a user who finishes by walking off gets the same answer as one who presses
        /// Enter. Shift+Enter breaks the line and the edit goes on.
        ///
        /// @note **A refused value keeps the editor open.** Enter and clicking away are both
        /// vetoable - a click on the form behind a popup goes through FormBase::readyToClose, which
        /// this form answers - so neither can lose an edit to a value nothing would take. The
        /// endings that cannot be vetoed are the window going away and the loop ending underneath
        /// it, and there a refusal means only what it always means: the value was not taken.
        ///
        /// @note This runs a message loop of its own and returns once the editor is gone, so
        /// anything the caller holds across the call - `accept` included - has to survive the user
        /// working elsewhere in the meantime. A sink may safely name the control the editor was
        /// opened over: that one is checked, and the sink is not called once it has gone.
        static EditResult run(const EditTarget&, const Text& source, AcceptEditFunc);
        /// @brief Whether an in-place editor is on screen.
        ///
        /// @note **There is one at a time, application-wide**, and this is what a caller asks
        /// before opening one. An editor runs a message loop of its own, so a request made before
        /// it opened - a timer tick, a key already queued - is dispatched **inside** that loop; and
        /// there is one caret and one focus, so a second editor standing over the first is one the
        /// user cannot see the end of. A request that arrives while one is up is dropped: the user
        /// is typing a name somewhere else, and the one they asked for before that is not the one
        /// in front of them.
        [[nodiscard]] static bool isRunning() { return s_target != nullptr; }
        [[nodiscard]] static bool isEditing(const Control& control) { return s_target == &control; }
    private:
        // Whether an editor is on screen. There is one of these for the application, because
        // there is one caret and one focus for it - see isRunning.
        inline static const Control* s_target{};
    };

    // Which keys can start an in-place edit in addition to F2.
    export enum class EditorActivation
    {
        Rename,   // F2
        Value,    // also Return and printable characters except Space
        Text      // also unmodified Return and every printable character
    };

    /// A control's own text given an in-place editor, and the gestures that open one. See Controls
    export template <IsControl HostClass>
    class WithInPlaceEdit : public HostClass
    {
    public:
        template <typename... Args>
        explicit WithInPlaceEdit(const CreateParams&, Args&&...);
    public:
        // Written out rather than taken from DECLARE_EVENT: the macro's connect helper names
        // connectEvent unqualified, which does not find a dependent base.
        template <typename F> using OnAcceptEdit = OnEvent<F>;
        EventConnection onAcceptEdit(auto&& callback)
        {
            return this->template connectEvent<AcceptEditEvent>(
                std::forward<decltype(callback)>(callback));
        }
        template <typename F> using OnEditFinished = OnEvent<F>;
        EventConnection onEditFinished(auto&& callback)
        {
            return this->template connectEvent<EditFinishedEvent>(
                std::forward<decltype(callback)>(callback));
        }
    public:
        // True if the editor ran or will open after layout. See Controls
        bool openEditor(std::wstring_view typed = {});
    protected:
        /// Which editor opens now, if any, asked each time one would open. The default is Editable
        /// while anything listens for the accepted value and None otherwise. A control with
        /// conditions of its own answers None under them and the base's answer otherwise, and a
        /// reader answers ReadOnly - see the class note.
        [[nodiscard]] virtual EditorMode editorMode() const;
        /// The value the editor opens on. It is this control's own text, which is what a control
        /// that keeps one shows. A control that **composes** its caption - out of the data item it
        /// stands for, or out of parts it puts together as it is asked to draw - keeps no text of
        /// its own, and states that caption here instead.
        ///
        /// @note **The geometry is not asked for again.** The editor is placed over the rect this
        /// control lays **its** text out in, so what is stated here is the run of glyphs standing
        /// in that rect - the caption as it is read, and not some longer name behind it.
        virtual void getEditorText(Text&) const;
        /// Hands the value the editor was left with to whatever takes it, while the editor is still
        /// up. The default raises AcceptEditEvent; a control that takes the value itself answers
        /// here instead.
        virtual void acceptEditorText(AcceptEditEvent&);
        // Whether to offer the initial value when the user has made no edits.
        [[nodiscard]] virtual bool offerUnchangedText() const { return false; }
        /// How far the editor may grow, measured on the **text** rather than on the window. The
        /// default is this control's own text rect width and no limit in height - floor and
        /// ceiling one number - which is what keeps a caption that **wraps** wrapped: the rect the
        /// editor covers is where this control lays its text out, so it is also where that text
        /// breaks.
        ///
        /// A control whose text does **not** wrap - one line, trimmed at the edge - wants the
        /// opposite. A ceiling wider than the covered rect, or none at all, is how a value too
        /// long for the control is read whole while it is being typed. Zero on an axis says no
        /// limit, and the monitor is then the only bound left.
        [[nodiscard]] virtual FloatPoint editorMaxTextSize(const FloatRect& textRect) const;
        /// What the editor completes from - a combo box, its items.
        [[nodiscard]] virtual const TextItems* editorSuggestions() const;
        /// Whether the click being answered opens the editor. It is asked once per click, before
        /// anything is dispatched, and only for a press on this control itself: a press on a part
        /// of it - a dropdown strip, a close button - is that part's. A control above may still
        /// refuse the editor on a click this answers yes to - see Control::mayDropPopupImplicitly.
        ///
        /// The default is **a click on the text of a control the user is already on**: the click
        /// that **picks** a control never edits it, or a control could never be picked without
        /// editing it, and the pointer has to be over the text rather than over an icon or a check
        /// mark.
        ///
        /// A control a click cannot pick answers on the first press instead - it already stands
        /// for the one thing it names, so the press has no other meaning to be kept apart from.
        /// A control that wants a condition of its own **on top** of the default says it with the
        /// base's answer as well, the way editorMode is written.
        [[nodiscard]] virtual bool clickOpensEditor() const;
        [[nodiscard]] virtual EditorActivation editorActivation() const
        {
            return EditorActivation::Rename;
        }
        void nestedKeyDown(KeyDownEvent&) override;
        void charPress(CharPressEvent&) override;
        void nestedControlFocusing(FocusEvent&) override;
        void focusChanged() override;
        void sizeChanged() override;
        void nestedPressDown(PressDownEvent&) override;
        void click(ClickEvent&) override;
        void nestedClick(NestedClickEvent&) override;
        void doubleClick(DoubleClickEvent&) override;
    private:
        /// Claims StdActions::rename for this control and answers it. Connected from the
        /// constructor, the way TextBox connects the edit actions.
        void connectRenameAction();
        /// Asks for the editor once the command that asked for it has unwound. See the body.
        void openEditorLater();
        void cancelClickEdit();
    private:
        // A rebuild destroys the timer with the control it would edit.
        UiTimer m_openRequest{};
        bool m_waitingForDoubleClick{ false };
        // Held while the editor waits for the form's layout to settle - see openEditor. Dropped
        // there, once it has, and with this control if a rebuild takes it first.
        ScopedEventConnection m_alignedRequest{};
        bool m_waitingForLayout{ false };
        // What was typed with a request that is waiting for the layout.
        std::wstring m_typed{};
        // Recorded as the press happens, because nothing afterwards can answer it:
        // Input::setMouseDown moves the focus **before** it dispatches the press, so by
        // click() the control reads focused whichever way the click went.
        bool m_wasCurrentBeforePress{ false };
        // The trailing release of a double click raises an ordinary click of its own,
        // indistinguishable from a lone one, and that pair means whatever double clicking means
        // here rather than an edit.
        bool m_doubleClicked{ false };
        // The last click would have opened the editor, and a control above refused it.
        bool m_editorRefused{ false };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    SingleLinePrompt::SingleLinePrompt(const CreateParams& params, Args&&... args)
        :
        PromptBox{ params, WordWrap::No, std::forward<Args>(args)... }
    {
    }

    // WithInPlaceEdit

    template <IsControl HostClass>
    template <typename... Args>
    WithInPlaceEdit<HostClass>::WithInPlaceEdit(const CreateParams& params, Args&&... args)
        :
        HostClass{ params, std::forward<Args>(args)... }
    {
        // Connected here rather than given to the timer as a construction property: MSVC rejects
        // a this-capturing lambda in a default member initializer.
        m_openRequest.onTick([this](TimerEvent&) {
            if (std::exchange(m_waitingForDoubleClick, false))
            {
                FormBase& form = this->form();
                if (!form.visible() || !form.isWindowFocused() || form.activePopup()
                    || Input::isMouseDown() || form.rightButtonDown() || !this->enabled(true)
                    || !this->containsNested(form.controlAtPoint(form.mouseDownPos())))
                {
                    return;
                }
            }
            const std::wstring typed = std::exchange(m_typed, {});
            const bool deferred = m_waitingForLayout;
            if (!openEditor(typed) && deferred)
            {
                this->template emitEvent<EditFinishedEvent>(EditResult::Canceled);
            }
        });
        connectRenameAction();
    }

    template <IsControl HostClass>
    bool WithInPlaceEdit<HostClass>::openEditor(const std::wstring_view typed)
    {
        cancelClickEdit();
        // **One editor at a time.** Every route here can arrive while another is already up - a
        // tick is dispatched by the loop the editor runs, and so is a key press - and false is what
        // lets the gesture that asked travel on. See InPlaceEdit::isRunning.
        // **A wait ends here whatever is decided below.** A request dropped while another editor is
        // up stays dropped; one left connected would open an editor nobody asked for, from the
        // first pass after that editor closes. What such a request kept of the keys goes with it.
        m_alignedRequest = {};
        m_typed.clear();
        if (std::exchange(m_waitingForLayout, false))
        {
            m_openRequest.stop();
            if (!this->visibleInTree())
                return false;
        }
        const EditorMode mode = editorMode();
        if (mode == EditorMode::None || InPlaceEdit::isRunning())
        {
            return false;
        }

        // **The rect is read off a settled layout.** A rebuild that made this control asks for the
        // editor before the pass that lays it out has run, and a platform that paints when the
        // compositor asks rather than when the queue empties can deliver a 0 ms tick ahead of
        // that pass. Asked for again from the pass that settles the form, on a tick of its own:
        // the handler runs inside the emit, so the connection is dropped above and not there.
        FormBase& form = this->form();
        if (!form.contentAligned())
        {
            m_waitingForLayout = true;
            m_typed = typed;
            m_alignedRequest = form.onAligned([this](FormAlignedEvent&){
                openEditorLater();
            });
            return true;
        }

        const FloatRect textRect = this->textBounds(this->formContext(), this->boundsInForm());
        const EditTarget target{
            .control = *this,
            .textRect = textRect,
            .textAnchor = this->horizontalTextAnchor(),
            .maxTextSize = editorMaxTextSize(textRect),
            .readOnly = mode == EditorMode::ReadOnly ? ReadOnly::Yes : ReadOnly::No,
            .typed = typed,
            .suggestions = editorSuggestions(),
            .textFormat = this->textFormat(),
            .offerUnchanged = offerUnchangedText()
        };
        // The call below runs a message loop and returns only once the editor is gone, so a local
        // outlives every read of it.
        Text source{};
        getEditorText(source);
        // Naming this control from inside the sink is safe: the editor stops offering the text
        // once its target is gone - see InPlaceEditRoot::offerText.
        WithInPlaceEdit* owner = this;
        ScopedEventConnection gone{ this->onDestroy([&owner](DestroyEvent&) {
            owner = nullptr;
        }) };
        const EditResult result = InPlaceEdit::run(target, source, [this](AcceptEditEvent& event) {
            acceptEditorText(event);
        });
        if (owner)
        {
            owner->template emitEvent<EditFinishedEvent>(result);
        }
        return true;
    }

    template <IsControl HostClass>
    EditorMode WithInPlaceEdit<HostClass>::editorMode() const
    {
        if (this->template hasEventListeners<AcceptEditEvent>())
            return EditorMode::Editable;
        return EditorMode::None;
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::getEditorText(Text& text) const
    {
        text << this->text();
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::acceptEditorText(AcceptEditEvent& event)
    {
        this->emitEvent(event);
    }

    template <IsControl HostClass>
    FloatPoint WithInPlaceEdit<HostClass>::editorMaxTextSize(const FloatRect& textRect) const
    {
        return { textRect.width(), 0.0f };
    }

    template <IsControl HostClass>
    const TextItems* WithInPlaceEdit<HostClass>::editorSuggestions() const
    {
        return nullptr;
    }

    template <IsControl HostClass>
    bool WithInPlaceEdit<HostClass>::clickOpensEditor() const
    {
        return m_wasCurrentBeforePress && this->isTextHovered();
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::nestedKeyDown(KeyDownEvent& event)
    {
        cancelClickEdit();
        // **The key is answered here rather than left to StdActions::rename's shortcut.** A key the
        // control handles never reaches the shortcut scopes, and this is the control that has to
        // answer: the subject walk starts at the focused control, and a container holding the
        // focus answers for itself rather than for the item it is on, so a tile inside a
        // StackView is not reached from a shortcut at all. The action states the same key so
        // that a menu line prints it.
        //
        // The editor opens from inside the press, which the focused-control walk allows for.
        const EditorActivation activation = editorActivation();
        const bool start = event.key == Keys::Return
            && ((activation == EditorActivation::Value && editorMode() == EditorMode::Editable)
                || (activation == EditorActivation::Text && event.modifiers.empty()));
        if ((event.key == Keys::F2 || start) && openEditor())
        {
            event.handled = true;
            return;
        }
        HostClass::nestedKeyDown(event);
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::charPress(CharPressEvent& event)
    {
        const EditorActivation activation = editorActivation();
        const wchar_t character = event.character();
        const bool start = activation == EditorActivation::Text
            || (activation == EditorActivation::Value && character != L' '
                && editorMode() == EditorMode::Editable);
        if (start && std::iswprint(character) && openEditor({ &character, 1 }))
            return;
        HostClass::charPress(event);
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::nestedControlFocusing(FocusEvent& event)
    {
        // **Before** the base, which is what carries the walk up to the container. The delegate
        // names where the user **was** only until that container has recorded its new current
        // item, and it does that from inside the base call below.
        //
        // Control::setFocusByPress raises this on **every** press, including a press on the
        // control that already holds the focus, so the case being detected is reported rather
        // than skipped.
        //
        // focusChanged cannot answer this: it is told after the move.
        if (event.control == this)
            m_wasCurrentBeforePress = Input::focusDelegate() == this;
        HostClass::nestedControlFocusing(event);
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::focusChanged()
    {
        cancelClickEdit();
        m_doubleClicked = false;
        HostClass::focusChanged();
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::sizeChanged()
    {
        cancelClickEdit();
        HostClass::sizeChanged();
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::nestedPressDown(PressDownEvent& event)
    {
        cancelClickEdit();
        HostClass::nestedPressDown(event);
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::click(ClickEvent& event)
    {
        // The click handler can move focus or run a nested message loop.
        const bool wouldOpen = !m_doubleClicked && clickOpensEditor();
        const bool opensEditor = wouldOpen && this->mayDropPopupImplicitly(event);
        m_editorRefused = wouldOpen && !opensEditor;
        m_wasCurrentBeforePress = false;
        m_doubleClicked = false;

        const bool keyboardClick = event.form.isKeyboardClick();
        if (opensEditor && !keyboardClick && editorMode() != EditorMode::None)
        {
            m_waitingForDoubleClick = true;
            m_openRequest.start(Platform::doubleClickTime());
        }
        HostClass::click(event);
        if (opensEditor && keyboardClick)
        {
            openEditor();
        }
    }

    // A click on a part of the control ends the run of presses the flags describe, as one on the
    // control itself does in click().
    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::nestedClick(NestedClickEvent& event)
    {
        if (&event.clickedControl != this)
        {
            m_wasCurrentBeforePress = false;
            m_doubleClicked = false;
        }
        HostClass::nestedClick(event);
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::doubleClick(DoubleClickEvent& event)
    {
        cancelClickEdit();
        // A pair whose first click was refused the editor is two ordinary clicks, and the second
        // edits the way one does.
        m_doubleClicked = !m_editorRefused;
        HostClass::doubleClick(event);
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::connectRenameAction()
    {
        // **Claiming says the command is about this control**; what is claimed says whether it can
        // run now. A host with nowhere for a new name to go has no rename at all - that is a
        // property of the control rather than a state it is in - so it says nothing and the walk
        // carries on up, and something above it may answer the same command for something else.
        // A host that has a sink and may not be renamed right now claims and reports disabled,
        // because the command is still about it: the line is grayed rather than dropped.
        this->onGetActionState([this](GetActionStateEvent& event){
            if (&event.action != &StdActions::rename)
                return;
            if (!this->template hasEventListeners<AcceptEditEvent>())
                return;
            event.claim({ .enabled = editorMode() == EditorMode::Editable });
        });

        this->onActionClick([this](ActionClickEvent& event){
            if (&event.action == &StdActions::rename)
                openEditorLater();
        });
    }

    // **The editor cannot open inside the menu that asked for it**, and a menu item runs its
    // command before it closes, so a command answered on the spot would open one there.
    //
    // The editor is a popup owned by this control, so it registers on **this** control's form -
    // which is the form the menu is registered on - and takes the menu's place there: the menu is
    // left standing with nothing guarding it. It is placed over this control's text as well, and
    // the menu is what that text is under.
    //
    // WM_TIMER is behind every message already queued, so the tick arrives once the input that
    // asked for the rename has been answered. A command presented from anywhere else pays one
    // tick for it, which is the same tick a rename asked for by a rebuild already waits.
    //
    // **It does not promise the menu has finished closing**: a modal loop pumps WM_TIMER too, and
    // the queue can empty inside one. What keeps that from standing two editors on screen is the
    // one-at-a-time test in openEditor.
    // TODO: should the request wait on there being no popup over this control's form, rather than
    // on the queue being empty? A popup's registration is guarded by identity, so an editor
    // opening as a menu closes does not lose the menu - but it is placed over a menu that is
    // still on screen.
    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::openEditorLater()
    {
        m_waitingForDoubleClick = false;
        m_openRequest.start(MilliSeconds{ 0u });
    }

    template <IsControl HostClass>
    void WithInPlaceEdit<HostClass>::cancelClickEdit()
    {
        if (std::exchange(m_waitingForDoubleClick, false))
        {
            m_openRequest.stop();
        }
    }
}
