module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.TextBox;

import ClaFi.Controls.Base.WithEditMode;
import ClaFi.Controls.Label;

import ClaFi.StdActions.Transfer;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;

import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Source;
import ClaFi.Core.Transfer.Formats;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;
import ClaFi.Diagnostic.Log;

namespace ClaFi::Controls
{

    // Whether the text the box shows may be changed through the box. See Controls
    export enum class ReadOnly
    {
        No,
        Yes
    };

    // How the box handles Enter while editing. See Controls
    export enum class EnterBehavior
    {
        Automatic, // submit in a switchable box, insert a line break in an always-editable box
        LineBreak,
        Submit
    };

    // The outcome of submitting or canceling an edit. See Controls
    export enum class EditResult
    {
        Accepted,
        Refused,
        Canceled   // Escape, or an unchanged value the target did not ask for
    };

    // The proposed text and the handler's response. See Controls
    export class AcceptEditEvent : public Event
    {
    public:
        AcceptEditEvent(Control& askedBy, const Text&);
        Control& askedBy; // the box or the dialog button that requested submission
        const Text& text;
        void refuse(std::wstring_view why);
        void refuse(); // the handler already showed a message
        [[nodiscard]] bool refused() const { return m_refused; }
        [[nodiscard]] const std::wstring& reason() const { return m_reason; }
    private:
        bool m_refused{ false };
        std::wstring m_reason{};
    };

    // When the caret readout receives its first position.
    export enum class InitialCaretReadout
    {
        OnFirstMove,  // Wait for the first caret move.
        Immediately   // Write the current position when the readout is bound.
    };

    // Selection and caret positions bounded by the current text. See Controls
    export struct TextSelection
    {
        TextRange range{};
        std::size_t caret{};
        [[nodiscard]] constexpr bool caretAtStart() const { return caret == range.start; }
        [[nodiscard]] constexpr std::size_t anchor() const
            { return caretAtStart() ? range.end() : range.start; }
    };

    export class TextBox;

    // The caret has come to rest somewhere new. See Controls
    export struct CaretMoveEvent : public EventOf<TextBox>
    {
        using EventOf<TextBox>::EventOf;
    };

    // The text has been changed through the box. See Controls
    export struct TextEditEvent : public EventOf<TextBox>
    {
        using EventOf<TextBox>::EventOf;
    };

    export using ::ClaFi::LinkClickEvent;
    export using ::ClaFi::GetLinkTooltipEvent;
    export using ::ClaFi::LinkContextPopupEvent;

    using TextBoxBase = WithEditMode<LabelWithTextLayout>;

    // A text box the user can type into.
    export class TextBox
        :
        public TextBoxBase,
        public IEditHistory
    {
    public:
        // Reports changes to the selected range. See Controls#textbox-selectionchangeevent
        struct SelectionChangeEvent : public EventOf<TextBox>
        {
            using EventOf<TextBox>::EventOf;
        };
    public:
        std::wstring_view diagnosticText() const override { return L"TextBox"; }
    public:
        template<typename... Args>
        explicit TextBox(const CreateParams&, Args&&...);
    public:
        // Whether the text may be changed through the box.
        DECLARE_WRITABLE_PROPERTY(ReadOnly, readOnly, setReadOnly, ReadOnly::No)
        // Shift+Enter still inserts a line break in a multiline box. See Controls#enterbehavior
        DECLARE_PROPERTY(EnterBehavior, enterBehavior, EnterBehavior::Automatic)
        // What the box shows, muted, while its text is empty.
        DECLARE_REF_PROPERTY(PlaceholderText, placeholderText, PlaceholderText{})
    public:
        // The caret has come to rest somewhere new. See Controls
        DECLARE_EVENT(CaretMoveEvent, OnCaretMove, onCaretMove)
        // Moving a bare caret leaves the range empty. See Controls#textbox-selectionchangeevent
        DECLARE_EVENT(TextBox::SelectionChangeEvent, OnSelectionChange, onSelectionChange)
        // A suggestion list can handle a key before it moves the caret.
        DECLARE_EVENT(KeyDownEvent, OnEditModeKeyDown, onEditModeKeyDown)
        // The text has been changed through the box. See Controls
        DECLARE_EVENT(TextEditEvent, OnTextEdit, onTextEdit)
        // Offered on submission. A handler can refuse the value and give a reason. See Controls
        DECLARE_EVENT(AcceptEditEvent, OnAcceptEdit, onAcceptEdit)
    public:
        // Refresh the saved value without overwriting a draft of that same value.
        void setSavedText(const Text&);
        // Remember the value for submission and Escape. Switchable boxes do this on entry.
        void beginEdit();
        // Offer the text and show any reason for refusal on the box. See Controls#textbox
        [[nodiscard]] EditResult submitEdit(Control& askedBy, bool submitUnchanged = false);
        void setErrorMessage(std::wstring_view); // empty clears the tooltip
        void showErrorMessage(); // display the stored message immediately
    public:
        // setCaretPosFromMouse Is calling from nestedPressDown, nestedContextPopup
        // and on popping in in-place edit form
        void setCaretPosFromMouse();
        [[nodiscard]] FloatPoint textOriginInForm() const; // top left of the text layout
        // Puts the caret where a host names it, with nothing selected.
        void setCaretPos(std::size_t pos);
        // Selects from one position to the caret's, where a host names them.
        void setSelection(std::size_t otherPos, std::size_t caretPos);
        void selectAll();
        // Where the caret stands, clamped to the text - the start of it where none was placed.
        [[nodiscard]] std::size_t caretPos() const;
        // Where the caret stands, both numbers counted from one - see TextLineColumn. A caret
        // that was never placed answers the start of the text, which is where ensureCaret puts
        // one.
        [[nodiscard]] TextLineColumn caretLineColumn() const;
        // Reports the line and column on caret moves and optionally when bound.
        template<typename Write>
        EventConnection bindCaretReadout(Write write,
            InitialCaretReadout initial = InitialCaretReadout::OnFirstMove);
        // What is selected, clamped to the text: empty at a bare caret and before one is placed.
        [[nodiscard]] TextRange selection() const;
        // The range and direction without the editor's typing state. See Controls
        [[nodiscard]] TextSelection selectionEndpoints() const;
        [[nodiscard]] std::wstring_view selectedPlainText() const;

        void setReadOnly(ReadOnly);
        void setPlaceholderText(PlaceholderText);

        // **What a box takes from the clipboard**, best first. Rich before plain: both are
        // reachable whenever either is, because the conversion between them runs in both
        // directions, so this order is the whole of what decides whether formatting survives a
        // paste.
        [[nodiscard]] static Transfer::FormatList pasteFormats();

        // The stamp is the input event that asked for the copy. A display server that authorises
        // the request refuses one naming no event, so a copy made outside an input event cannot
        // take the clipboard - see Transfer::Clipboard::set.
        void copySelectedText(InputStamp);
        void cutSelectedText(InputStamp);
        void pasteClipboardText();

        void replaceSelectedText(std::wstring_view);
        void replaceAllText(std::wstring_view value); // one edit in the undo history
        void deleteSelectedText();

        // The box's own edits, and none while it is read-only. See Controls#textbox-history
        [[nodiscard]] std::size_t undoDepth() const override;
        [[nodiscard]] std::size_t redoDepth() const override;
        void writeUndoStep(std::size_t i, Text&) const override;
        void writeRedoStep(std::size_t i, Text&) const override;
        // Each walk leaves the caret where the last step it crossed left it, on what changed.
        void undo(std::size_t steps) override;
        void redo(std::size_t steps) override;

        // Selects the text of the anchor of that name and brings its line to the top of the view.
        bool goToAnchor(std::wstring_view name);
        // Back to where the box stood before the last jump, forward again - Alt+Left and Alt+Right.
        void goBack();
        void goForward();
        [[nodiscard]] bool canGoBack() const { return !m_backHistory.empty(); }
        [[nodiscard]] bool canGoForward() const { return !m_forwardHistory.empty(); }

        // A step down is the last line's height, read off the layout the measuring pass left.
        [[nodiscard]] ScrollMetrics scrollMetrics() const override;
    protected:
        const EditProps* editProps() const override;
        // Selects and scrolls to the match. See Control-Foundation#searchresult-movetomatch
        void showSearchMatch(std::size_t part, TextRange) override;
        // Collapses the selection onto the caret, where it still stands on the match.
        void hideSearchMatch(std::size_t part, TextRange) override;
        // The hand over a link the box follows, and the I-beam over the rest of the text. A box
        // that takes no input takes no caret either, so the arrow is the honest answer while it
        // is disabled.
        [[nodiscard]] CursorShape cursor() const override;
        // The caret while the box is in edit mode, the box otherwise. A box taller than the
        // viewport holding it is on screen the moment its first line is, so its own bounds name a
        // scroll answered before the caret is anywhere near view; out of edit mode the caret is
        // not in use, and a box landed on is shown whole.
        [[nodiscard]] FloatRect scrollHotspot() const override;
        // The caret, not the box, and for the same reason as scrollHotspot: what the commands in
        // the menu act on is the caret and the selection around it, so a menu dropped under a box
        // several lines tall is nowhere near either.
        [[nodiscard]] FloatRect contextMenuAnchor() const override;
        // The rect a caret standing before that position takes, in form space - what a popup
        // placed at a position in the text is placed by. Clamped to the text.
        [[nodiscard]] FloatRect caretRectInForm(std::size_t pos) const;
        // The caret's one drawing site - the blink, the visual state and the window's focus meet.
        void paintOwnText(PaintEvent&) override;
        // The placeholder while the text is empty, and the box's own layout over it for the caret.
        DrawTextResult drawText(PaintEvent&, const FloatRect& textBounds, const Text&) override;
        // Room for the placeholder while the text is empty, and a flex space at its floor.
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&) override;
        // What the layout is told when the box's text has moved. An edit reaches a paragraph or
        // two, and the rest of the document keeps the shaping it has - which is what the base's
        // answer, stating the whole text, cannot do.
        void syncLayoutText() const override;
        // Called after layout receives the text. A null edit means a full update.
        virtual void layoutTextChanged(const Text&, const TextEdit*) const {}
        void focusChanged() override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void doubleClick(DoubleClickEvent&) override;
        void tripleClick(TripleClickEvent&) override;
        // Defined in TextBox.cpp: the standard edit menu is built there, and the menu pulls in
        // the Grid the whole of it is built on. Nothing that merely uses a text box should have
        // to import that.
        void nestedContextPopup(ContextPopupEvent&) override;
        void nestedDrag(DragEvent&) override;
        // Keyboard events
        void editModeKeyDown(KeyDownEvent&) override;
        [[nodiscard]] bool takesLineBreaks(KeyModifiers) const override;
        void editModeCharPress(CharPressEvent&) override;
        // Return selects all text. An editable box also saves the text for Escape.
        void editModeEntered(EditModeTrigger trigger) override;
        [[nodiscard]] bool tryAcceptEdit() override;
        void editModeLeft(bool accepted) override;   // Escape puts that text back
        // The tail every edit shares. The caret is asked for after the pass rather than now: an
        // edit can add or drop a row, and the box's height and the scroll range that follows it
        // are the alignment's to give - see Control::scrollHotspot. A box that keeps something
        // about the text beside the text - a list of what the caret's word completes to - takes
        // its cue here, after the base's own tail.
        virtual void textEdited();
        // The tail every caret move shares, the box gaining or losing the focus included. It
        // ends the undo run as well as restarting the blink: a run is what the user typed
        // without looking away, so a click or an arrow key closes one with the text untouched.
        // An edit moves the caret without coming through here; textEdited is its tail.
        virtual void caretMoved();
        // A selection range starts unset, which is what a text box with no caret in it looks
        // like - EditProps::caretPos answers k_maxSize and no caret is painted. Anything
        // that measures from the caret has to be given one first, and the start of the text is
        // where a caret that was never placed belongs. Answers the range an edit acts on once
        // there is a caret to answer from: what is selected, which is empty at a bare caret.
        TextRange ensureCaret();
        // The one door every edit goes through, and what keeps the history whole: a text written
        // to around this would leave every position recorded in the history naming a string that
        // is gone. Being that door is also what makes it the whole of what read-only refuses.
        // The kind is what says whether this edit joins the run before it.
        //
        // The range is passed rather than read off the selection, because for the delete keys
        // the two differ: the key names a range of its own with nothing selected, and the
        // selection is still where undoing the key has to put the caret back. `landing` is where
        // the selection stands once the edit is in, and where a redo puts it back; none leaves
        // the caret collapsed after the inserted text. See TextEngine-Types#step-names
        void applyEdit(TextRange range, const Text& inserted, EditKind, const Text& stepName = {},
            const std::optional<EditSelection>& landing = std::nullopt);
        // Formats the selection or changes the typing style at a caret. See TextEngine-Types#edits
        void formatSelection(const TextLayer& change, const Text& stepName);
        [[nodiscard]] const TextLayer& typingStyle() const;
        void setTypingStyle(const TextLayer&, const Text& stepName);
        // Whether following a link requires Ctrl. See Controls
        [[nodiscard]] virtual bool linksRequireCtrl() const;
        // Where Home takes a caret with Ctrl up: the start of the row it stands on.
        [[nodiscard]] virtual std::size_t rowHome(CaretHit) const;
        // A field may refuse a paste before it changes the selection or the history. See Controls
        [[nodiscard]] virtual bool acceptPaste(const Text&) { return true; }
        // A paste has gone in over that range of the text, as one edit of its own.
        virtual void textPasted(const TextRange&) {}
    private:
        // What one page press crosses, and the rect the view is moved by to show it.
        struct PageMove
        {
            CaretHit hit;
            FloatRect page;
        };
        // Where the box stands: what is selected, and the position the view shows at its top.
        struct JumpHistoryEntry
        {
            EditSelection selection{};
            std::size_t viewTop{ 0 };
        };
        using JumpHistory = std::vector<JumpHistoryEntry>;
    private:
        // Answers the framework's edit actions - see the definition for why they are not
        // answered in nestedKeyDown. Defined in TextBox.cpp, which is what keeps the standard
        // actions out of the interface every user of a text box imports.
        void connectEditActions();
        void clearErrorMessage();
        // The rect the text is laid out in, in this control's own coordinates. Everything the
        // keyboard measures goes through here rather than through boundsInForm: targetX below
        // outlives a single press, while the box's place on the form does not, so a scroll under
        // the caret would move a remembered form x out from under the column it names.
        [[nodiscard]] FloatRect textBoundsInControl() const;
        // The position a point names, the point being in the same space as textBounds.
        [[nodiscard]] CaretHit caretHitAt(const FormContext&, const FloatRect& textBounds, FloatPoint) const;
        [[nodiscard]] FloatRect caretRect(const FloatRect& textBounds, CaretHit) const;
        [[nodiscard]] CaretHit posOnNextRow(const FloatRect& textBounds, CaretHit, ScrollDirection) const;
        [[nodiscard]] PageMove posOnNextPage(const FloatRect& textBounds, CaretHit, ScrollDirection) const;
        // Whether the point the mouse went down at falls inside the current selection. What it
        // is for is the right click: the menu it opens carries Copy and Cut, which act on the
        // selection, so a click aimed at the selection must leave the selection standing.
        [[nodiscard]] bool mousePosInSelection() const;
        [[nodiscard]] bool followsLinks(KeyModifiers) const override;
        [[nodiscard]] bool clickFollowsLink(const ClickEvent&) const override;
        [[nodiscard]] std::optional<LinkSpan> contextLink(const ContextPopupEvent&) const override;
        [[nodiscard]] std::optional<LinkSpan> linkAtCaret() const;
        bool followLinkAtCaret(KeyDownEvent&);
        void followLink(const LinkSpan&, InputStamp) override;
        void writeLinkTooltip(AdjustTooltipEvent&) const override;
        void appendLinkTooltip(Text&) const override;
        [[nodiscard]] JumpHistoryEntry captureJumpHistoryEntry() const;
        // Restores the saved selection and scroll position within the current text.
        void restoreJumpHistoryEntry(const JumpHistoryEntry&);
        // Scrolls the line holding a position to the top of the view.
        void scrollLineToTop(std::size_t pos);
        // Adjusts saved selections and scroll positions for an edit made through the box.
        void adjustJumpHistoryForEdit(const TextEdit&);
        // Drops the history, for a change to the text the box cannot account for.
        void clearJumpHistory();
        // setSelection for a key, keeping the column a run of vertical presses remembers.
        void setSelectionKeepingColumn(std::size_t otherPos, std::size_t caretPos);
        [[nodiscard]] EditSelection currentEditSelection() const;
        // Puts the caret where an undone or redone step left it.
        void applySelection(const EditSelection&);
        void finishUndoRedo(const std::optional<EditSelection>&, TextStamp before);
        void notifyCaretAndSelection();
        // Asks every presenter of the edit actions again: an edit, a caret move and the focus
        // arriving or leaving each move what the box answers, and both tails end in it.
        void invalidateEditActions();
        void rememberTargetX(const FloatRect& textBounds, std::size_t caretPos);
        // Makes the caret solid and starts its interval over. Every move of the caret and every
        // edit ends here: a caret left on its own schedule is dark for half the time, including
        // the moment the user has just put it somewhere and is looking for it.
        void restartCaretBlink();
        void scheduleCaretBlink();
        void blinkCaret();
    private:
        EditProps m_editProps;
        TextRange m_reportedSelection{};
        // A refused draft keeps its original value across a change of focus.
        std::optional<Text> m_textAtEntry{};
        bool m_submitting{ false };
        std::wstring m_errorMessage{};
        // Deltas, not snapshots - see TextHistory. It holds no reference to the box's text, so
        // it may stand anywhere among these members.
        TextHistory m_history;
        std::vector<TextLayer> m_typingStyles{}; // history indices survive a reallocation
        std::size_t m_typingStyle{};
        std::size_t m_typingStyleAt{};
        UiTimer m_caretTimer;
        // Where the box stood before each jump, newest last, and after each step back.
        JumpHistory m_backHistory;
        JumpHistory m_forwardHistory;
        // Which half of the blink the caret stands in - see paintOwnText for whether it is drawn.
        bool m_caretOn{ true };
        // The edit that produced a text the layout has not been told about yet, recorded by
        // applyEdit and consumed by the next syncedLayout - which is what lets a paragraph the
        // edit did not reach keep the shaping it has. Every other route that writes the text -
        // undo, redo, a host calling setText - leaves this empty, and the layout is handed the
        // whole text the way it always was.
        mutable std::optional<TextEdit> m_pendingEdit;
        // The length of the text the layout holds - what a pending edit's delta is checked against.
        mutable std::size_t m_layoutTextLength{ 0 };
    };

    // A fixed-width line and column reading, aligned to the left as the digit count changes.
    export class CaretReadout : public LabelWithTextLayout
    {
    public:
        CaretReadout(const CreateParams&, TextBox& box, FixedWidth width, std::function<Text(std::wstring)> format);
    private:
        ScopedEventConnection m_move;
    };


    //-------------------------------------------------------------------------


    template<typename ...Args>
    TextBox::TextBox(const CreateParams& params, Args&&... args)
        :
        TextBoxBase{
            params,
            Elements::TextBox,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            std::forward<Args>(args)...
        },
        INIT_PROPERTY(readOnly),
        INIT_PROPERTY(enterBehavior),
        INIT_PROPERTY(placeholderText)
    {
        m_caretTimer.onTick(this, &TextBox::blinkCaret);
        // Phase and editable never change for a box: it is drawn in the paint phase, and it keeps
        // the row a trailing newline opens because a caret has to be able to stand on it.
        m_layout.setEventPhase(EventPhase::Paint);
        m_layout.setEditable(true);
        connectEditActions();
        if (editModeSwitching() == EditModeSwitching::Yes && isInEditMode())
            beginEdit();
    }

    void TextBox::setCaretPosFromMouse()
    {
        if (Input::mouse().active())
        {
            PointInForm mousePos = form().mouseDownPos();
            const FormContext& formContext = this->formContext();
            FloatRect thisRect = boundsInForm();
            FloatRect textBounds = this->textBounds(formContext, thisRect);

            const CaretHit hit = caretHitAt(formContext, textBounds, mousePos);
            m_editProps.affinityTrailing = hit.trailing;
            setCaretPos(hit.pos);
        }
    }

    void TextBox::setCaretPos(const std::size_t pos)
    {
        setSelection(pos, pos);
    }

    void TextBox::selectAll()
    {
        m_editProps.selRange = { 0, k_maxSize };
        // The caret stands at the end, as HexView's does - a select all names no side of its own.
        m_editProps.caretOnLeft = false;
        caretMoved();
        scrollIntoView();
    }

    TextLineColumn TextBox::caretLineColumn() const
    {
        // Through the synced layout, which is what carries an edit the layout has not been told
        // about yet into the paragraph offsets this reads. Asking here does the work the next
        // paint would have done and nothing more.
        return syncedLayout(formContext(), textBoundsInControl()).lineColumnAt(caretPos());
    }

    template<typename Write>
    EventConnection TextBox::bindCaretReadout(Write write, const InitialCaretReadout initial)
    {
        if (initial == InitialCaretReadout::Immediately)
            write(caretLineColumn().readout());
        return onCaretMove([write = std::move(write)](CaretMoveEvent& event) {
            write(event.sender().caretLineColumn().readout());
        });
    }

    Transfer::FormatList TextBox::pasteFormats()
    {
        return { Transfer::ClaFiText::format(), Transfer::PlainText::format() };
    }

    void TextBox::copySelectedText(const InputStamp stamp)
    {
        // With nothing selected, leave the clipboard alone.
        const TextRange range = selection();
        if (!range.hasText())
            return;

        // **The text in, the styles it names and the box's format.** Plain text is advertised out
        // of the conversion table, so an application that has never heard of this framework
        // pastes what it can read without this site knowing such an application exists.
        Transfer::Source source{};
        Transfer::addText(source, text().selectedText(range), textFormat());
        formContext().clipboard().set(std::move(source), stamp);
    }

    void TextBox::cutSelectedText(const InputStamp stamp)
    {
        const TextRange range = selection();
        if (!range.hasText())
            return;
        copySelectedText(stamp);
        applyEdit(range, Text{}, EditKind::Replace, Text{ L"Cut" });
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

        const TextRange range = ensureCaret();
        const std::size_t start = selection().start;
        applyEdit(range, pasted.value(), EditKind::Replace, Text{ L"Paste" });
        textPasted({ start, pasted->plainText().size() });
    }

    void TextBox::replaceSelectedText(std::wstring_view sw)
    {
        applyEdit(ensureCaret(), Text{ sw }, EditKind::Replace);
    }

    void TextBox::deleteSelectedText()
    {
        const TextRange range = selection();
        if (!range.hasText())
            return;
        applyEdit(range, Text{}, EditKind::Replace);
    }

    FloatRect TextBox::scrollHotspot() const
    {
        // Placed or not is the range's start: a whole-text selection holds k_maxSize as its length.
        if (!isInEditMode() || !m_editProps.hasCaret())
            return TextBoxBase::scrollHotspot();

        const FloatRect textBounds = textBoundsInControl();
        FloatRect result = caretRect(textBounds, { m_editProps.caretPos(), m_editProps.affinityTrailing });
        // The caret is drawn at the left edge of the rect the layout answers with, and the width
        // of the character it stands before says nothing about where the eye is looking.
        result.right = result.left;
        return result;
    }

    FloatRect TextBox::contextMenuAnchor() const
    {
        // A box that was never given a caret has no place inside itself to name, and the whole
        // box is then the honest answer.
        if (!m_editProps.hasCaret())
            return TextBoxBase::contextMenuAnchor();

        // Measured in **form** space by handing the form rect in: textBounds and caretRect both
        // answer in whatever space the rect they are given is in, so nothing is converted
        // afterwards. Same route Control::nestedAdjustTooltip takes for an OverText anchor.
        const FloatRect textBounds = this->textBounds(formContext(), boundsInForm());
        return caretRect(textBounds, { m_editProps.caretPos(), m_editProps.affinityTrailing });
    }

    FloatRect TextBox::caretRectInForm(const std::size_t pos) const
    {
        const FloatRect textBounds = this->textBounds(formContext(), boundsInForm());
        return caretRect(textBounds, { std::min(pos, text().plainText().size()), false });
    }

    void TextBox::setSelectionKeepingColumn(std::size_t otherPos, std::size_t caretPos)
    {
        // don't touch caretOnLeft if they are equal - it remembers the user's input
        if (caretPos < otherPos)
            m_editProps.caretOnLeft = true;
        else if (caretPos > otherPos)
            m_editProps.caretOnLeft = false;

        m_editProps.selRange = TextRange{ caretPos, 0 }.covering({ otherPos, 0 });
        caretMoved();
    }

    void TextBox::paintOwnText(PaintEvent& event)
    {
        m_editProps.caretVisible = m_caretOn
            && visualState().focused
            && event.windowFocusedFactor() >= 1.0f;
        TextBoxBase::paintOwnText(event);
    }

    // The whole text only when this box cannot say what changed. An edit describes the text as it
    // stood, and a text rewritten whole since, such as by an undo handled before the paint the key
    // asked for, is another text. The lengths agreeing is what says the two are one story; where
    // they do not, the whole text is stated and nothing is assumed.
    void TextBox::syncLayoutText() const
    {
        const Text& text = this->text();
        bool incremental = false;
        if (m_pendingEdit.has_value())
        {
            const std::ptrdiff_t expected = static_cast<std::ptrdiff_t>(m_layoutTextLength)
                + m_pendingEdit.value().delta();
            incremental = expected == static_cast<std::ptrdiff_t>(text.plainText().size());
        }

        if (!incremental || !m_layout.applyTextEdit(text, m_pendingEdit.value()))
            m_layout.setText(text);
        m_layoutTextLength = text.plainText().size();

        // The edit is handed on whenever the lengths agreed, whether or not the layout took it:
        // it describes what the text did either way, and only the layout has a reason to decline.
        layoutTextChanged(text, incremental ? &m_pendingEdit.value() : nullptr);

        // One edit, one chance to use it: a record left standing would be applied to a change it
        // does not describe.
        m_pendingEdit.reset();
    }


    void TextBox::focusChanged()
    {
        TextBoxBase::focusChanged();
        // A box holding the focus is where typing goes, so it shows a caret whether or not one was
        // ever placed in it - otherwise a box reached by Tab has nothing to blink. Leaving the box
        // takes the same route: restartCaretBlink schedules nothing while the focus is elsewhere,
        // so the timer stops on the spot rather than on its next tick.
        if (isFocused())
            ensureCaret();
        caretMoved();
    }

    void TextBox::nestedPressDown(PressDownEvent& event)
    {
        clearErrorMessage();
        setCaretPosFromMouse();
        TextBoxBase::nestedPressDown(event);
    }

    void TextBox::doubleClick(DoubleClickEvent& event)
    {
        TextBoxBase::doubleClick(event);
        if (event.propagationStopped())
            return;
        const FormContext& formContext = this->formContext();
        FloatRect textBounds = this->textBounds(formContext, boundsInForm());
        CaretHit hit = caretHitAt(formContext, textBounds, event.clickPos());
        m_editProps.selRange = textEngine().wordAt(text(), hit.pos);
        m_editProps.caretOnLeft = false;
        caretMoved();
        event.stopPropagation(); // to prevent nestedPressDown()
    }

    void TextBox::tripleClick(TripleClickEvent& event)
    {
        TextBoxBase::tripleClick(event);
        if (event.propagationStopped())
            return;
        const FormContext& formContext = this->formContext();
        FloatRect textBounds = this->textBounds(formContext, boundsInForm());
        CaretHit hit = caretHitAt(formContext, textBounds, event.clickPos());
        m_editProps.selRange = text().paragraphRangeAt(hit.pos);
        m_editProps.caretOnLeft = false;
        caretMoved();
        event.stopPropagation(); // to prevent nestedPressDown()
    }

    void TextBox::nestedDrag(DragEvent& event)
    {
        TextBoxBase::nestedDrag(event);

        if (event.propagationStopped())
            return;
        event.lockHoveredControl();

        const FormContext& formContext = this->formContext();
        FloatRect thisRect = boundsInForm();
        FloatRect textBounds = this->textBounds(formContext, thisRect);

        // Both ends of the drag are asked of **one** layout. caretHitAt syncs before it answers,
        // and a sync gathers and compares the whole text - so asking it twice pays that twice over,
        // for a text that cannot have changed between the two questions. This runs on every
        // pointer move, and a move that costs more than the pointer's own sample interval leaves
        // input pending at all times, which is what holds WM_PAINT off until the pointer stops.
        const FloatPoint startPos = event.startPos();
        const FloatPoint currentPos = event.currentPos();
        const auto [layout, origin] = positionedLayout(formContext, textBounds);

        std::size_t otherPos = layout.caretPos(startPos - origin).pos;
        std::size_t caretPos = layout.caretPos(currentPos - origin).pos;
        setSelection(otherPos, caretPos);
    }

    void TextBox::editModeCharPress(CharPressEvent& event)
    {
        std::wstring_view sw;
        if (event.character() == Keys::Return)
            sw = L"\n";
        else
        {
            if (!std::iswprint(event.character()))
                return;
            sw = std::wstring_view{ &event.character(), 1 };
        }
        // A run of plain typing is one step to undo. A character written over a selection is a
        // step of its own: the user drew the boundary it replaced.
        const TextRange range = ensureCaret();
        const EditKind kind = range.length
            ? EditKind::Replace
            : EditKind::Typing;
        if (m_typingStyle && !range.length && m_typingStyleAt == range.start)
        {
            const Text inserted{ text().styles(), ScopedText<std::wstring_view&>{ typingStyle(), sw } };
            applyEdit(range, inserted, kind);
        }
        else
        {
            applyEdit(range, Text{ sw }, kind);
        }
    }

    TextRange TextBox::ensureCaret()
    {
        if (!m_editProps.hasCaret())
            m_editProps.selRange = { 0, 0 };
        return m_editProps.selRange;
    }

    void TextBox::applyEdit(TextRange range, const Text& inserted, EditKind kind,
        const Text& stepName, const std::optional<EditSelection>& landing)
    {
        // Every replacement arrives here - the delete keys, typing, the edit
        // actions and the box's own replace and delete calls - so one refusal covers all of them.
        // A host still writes the text of a read-only box through setText.
        if (m_readOnly == ReadOnly::Yes)
            return;

        const EditSelection before = currentEditSelection();

        // What the text is about to have done to it, clamped the way replaceText clamps it, so the
        // layout is told the edit that happened rather than the one that was asked for.
        const TextEdit thisEdit{
            .replacedRange = range.clampedTo(text().plainText().size()),
            .insertedLength = inserted.plainText().size(),
        };
        // Merged rather than replaced: a held key delivers characters faster than the paint loop
        // consumes them, so several edits reach the text before anything asks the layout about it.
        // A record that only carried the last of them would describe a change the text did not
        // make, and syncedLayout would then state the whole text - which is the freeze a run of
        // typing used to end in.
        m_pendingEdit = m_pendingEdit.has_value()
            ? TextEdit::merged(m_pendingEdit.value(), thisEdit)
            : thisEdit;
        adjustJumpHistoryForEdit(thisEdit);

        applySelection(m_history.replaceText(text(), kind, range, inserted, stepName,
            before, landing));
        textEdited();
    }

    std::size_t TextBox::rowHome(const CaretHit caretHit) const
    {
        return syncedLayout(formContext(), textBoundsInControl()).rowStart(caretHit);
    }

    FloatRect TextBox::textBoundsInControl() const
    {
        return textBounds(formContext(), FloatRect::FromSize(scaledSize()));
    }

    CaretHit TextBox::caretHitAt(const FormContext& formContext, const FloatRect& textBounds,
        FloatPoint pt) const
    {
        const auto [layout, origin] = positionedLayout(formContext, textBounds);
        return layout.caretPos(pt - origin);
    }

    FloatRect TextBox::caretRect(const FloatRect& textBounds, CaretHit caretHit) const
    {
        const auto [layout, origin] = positionedLayout(formContext(), textBounds);
        FloatRect result = layout.getCaretRect(caretHit);
        result.offset(origin);
        return result;
    }

    CaretHit TextBox::posOnNextRow(const FloatRect& textBounds, CaretHit caretHit,
        ScrollDirection direction) const
    {
        const auto [layout, origin] = positionedLayout(formContext(), textBounds);
        std::optional<float> targetX = m_editProps.targetX;
        if (targetX.has_value())
            targetX = targetX.value() - origin.x;
        return layout.posOnNextRow(caretHit, direction, targetX);
    }

    TextBox::PageMove TextBox::posOnNextPage(const FloatRect& textBounds, CaretHit caretHit,
        ScrollDirection direction) const
    {
        const bool forward = direction == ScrollDirection::ToEnd;
        const FloatRect sourceRect = caretRect(textBounds, caretHit);

        // The viewport in this control's own coordinates, which is the space the caret is
        // measured in. A page is a distance on screen, and nothing about where the caret happens
        // to stand inside the view says what that distance is.
        //
        // **The view a glide is heading for, not the one on show.** A held page key repeats faster
        // than the 220ms glide it starts, so the view a press reads is still on its way to where
        // the press before it sent it. Measuring from that view names the screenful the previous
        // press already claimed, and the caret lands back inside it - a held key would then
        // travel one page and stop. ScrollBox answers the request the same way, so the page this
        // names is laid against the one in flight and the two accumulate.
        FloatRect view = visibleRectInControl();
        view.offset(viewTravelRemaining());

        // ScrollBox measures against its client rect, which is the viewport inset by this margin
        // at both ends. A page of exactly that height is what makes the two overlaps it compares
        // equal below, and their minimum is the distance the view travels. A box shorter than one
        // row still moves by a row, so a page press is never weaker than an arrow.
        const float margin = scaler().scaled8;
        const float pageExtent = std::max(view.height() - 2.0f * margin, sourceRect.height());

        // The caret's own row, with one scrolled out of sight standing at the edge of the view it
        // went off: a row nobody can see names no place to measure from.
        FloatRect sourceRow = sourceRect;
        if (sourceRow.top < view.top)
            sourceRow.offset(0.0f, view.top - sourceRow.top);
        else if (sourceRow.bottom > view.bottom)
            sourceRow.offset(0.0f, view.bottom - sourceRow.bottom);

        // A screenful on from the edge the move leads with - the row's top going forward, its
        // bottom going back - so what the user was reading is still under the caret one screenful
        // further on, and a press passes the same text whichever way it goes.
        const float targetY = forward
            ? sourceRow.top + pageExtent
            : sourceRow.bottom - pageExtent;
        PageMove result{};
        result.hit = caretHitAt(formContext(), textBounds,
            { m_editProps.targetX.value_or(sourceRect.left), targetY });
        FloatRect hitRect = caretRect(textBounds, result.hit);

        // **The view travels the distance the caret traveled, which is the screenful settled on a
        // row.** A screenful names a point, and the caret can only stand on the row holding that
        // point, so it arrives short of the screenful by however far into that row the point
        // fell. A view given the whole screenful takes that difference out of the caret's place
        // in it, and a held key adds one up per press until the caret has climbed out of the
        // view. Measured off the caret instead, the two keep step for as long as the key is
        // held, and what the view gives up is a sliver of a row it has already shown - a press
        // passes nothing unseen either way.
        //
        // **Top to top, both directions.** The distance is the caret's, and the leading edge is
        // only where the screenful was counted from: measured from the row's bottom going back, the
        // view is handed the row's own height on top of the screenful, so it passes a row unseen
        // and the caret slides a whole row down the view on every press.
        //
        // The page is stated as the rect the view **becomes**: the client area carried by that
        // distance. ScrollBox puts a rect no taller than its client area against the leading
        // edge, so naming that rect moves the view by exactly the travel, whichever way it goes.
        const float travel = hitRect.top - sourceRow.top;
        result.page.top = view.top + margin + travel;
        result.page.bottom = result.page.top + pageExtent;

        // The caret keeps the place in the view it had, and the row it lands on is not the row it
        // left: a taller row at the same offset reaches past the edge, and a caret that was out
        // of sight starts from the edge itself. Either way the caret is drawn on the sliver of
        // the row that is left, inside the fade ScrollBox paints at that edge - on screen and
        // impossible to find. One step **into** the page puts it on the first row shown whole. Only
        // the caret moves: the view keeps the travel it was given, so the step costs no coverage.
        if (hitRect.top < result.page.top || hitRect.bottom > result.page.bottom)
        {
            const ScrollDirection inward = hitRect.top < result.page.top
                ? ScrollDirection::ToEnd
                : ScrollDirection::ToBegin;
            result.hit = posOnNextRow(textBounds, result.hit, inward);
            hitRect = caretRect(textBounds, result.hit);
        }

        // The page carries the column the caret came to rest in, so a view that has to move
        // sideways to show the caret moves with the same request.
        result.page.left = hitRect.left;
        result.page.right = hitRect.left;
        return result;
    }

    bool TextBox::mousePosInSelection() const
    {
        // A keyboard-raised menu has no point to test, and an empty selection contains nothing.
        if (!Input::mouse().active())
            return false;
        const TextRange range = selection();
        if (!range.length)
            return false;

        const FormContext& formContext = this->formContext();
        FloatRect textBounds = this->textBounds(formContext, boundsInForm());
        CaretHit hit = caretHitAt(formContext, textBounds, form().mouseDownPos());
        // The character under the pointer, not the insertion point the hit names: a click on the
        // trailing half of the last selected character answers the position after it, which the
        // range does not contain, and that half of the glyph is highlighted like the rest.
        const std::size_t charPos = hit.trailing ? hit.pos - 1 : hit.pos;
        return range.contains(charPos);
    }

    void TextBox::applySelection(const EditSelection& selection)
    {
        m_editProps.selRange = selection.range;
        m_editProps.caretOnLeft = selection.caretOnLeft;
        m_editProps.affinityTrailing = selection.affinityTrailing;
        m_typingStyle = selection.typingStyle;
        m_typingStyleAt = selection.range.start;
    }

    void TextBox::rememberTargetX(const FloatRect& textBounds, std::size_t caretPos)
    {
        if (m_editProps.targetX.has_value())
            return;
        m_editProps.targetX = caretRect(textBounds, { caretPos, m_editProps.affinityTrailing }).left;
    }

    void TextBox::restartCaretBlink()
    {
        m_caretOn = true;
        scheduleCaretBlink();
        invalidate();
    }

    void TextBox::scheduleCaretBlink()
    {
        // A box nobody is typing in has no caret to blink, and the rate is the user's to set -
        // zero is the setting for a caret that holds still. Either way nothing is scheduled, and
        // the caret keeps the state it was last put in.
        //
        // The **visual** focus, not Input's: a menu opened on this box holds the real one, and the
        // box goes on being what the user is typing into - see Control::visualState.
        const MilliSeconds interval = Platform::caretBlinkTime();
        if (visualState().focused && interval.value)
            m_caretTimer.start(interval);
        else
            m_caretTimer.stop();
    }

    void TextBox::blinkCaret()
    {
        // focusChanged stops the timer when the focus leaves, so this is the backstop for a focus
        // that moved some other way - and it costs one state read per half second.
        if (!visualState().focused)
        {
            m_caretTimer.stop();
            return;
        }
        m_caretOn = !m_caretOn;
        scheduleCaretBlink();
        invalidate();
    }

}
