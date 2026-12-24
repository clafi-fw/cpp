module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.CodeEditor;

import ClaFi.Controls.CodeView;
import ClaFi.Controls.DropList;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Read the indentation unit from each new text. See Controls#detectindent
    export enum class DetectIndent
    {
        No,
        Yes
    };

    // Which names a place on a line lists. See Controls#completionlist
    enum class CompletionScope : std::uint8_t
    {
        Global,   // what stands on its own - the text's own names, the list's, the keywords
        Member,   // what follows a dot - the methods and properties of the subject's classes
        Title     // what a title block's line takes - its keys, or the values of the key it states
    };

    // A name the completion list can show: what it completes to and where it is listed.
    struct CompletionItem
    {
        CompletionScope scope{ CompletionScope::Global };
        const Syntax::CompletionEntry* owner{ nullptr };   // a member's class - null elsewhere
        std::wstring name{};
        Syntax::CompletionKind kind{};
        const Syntax::CompletionEntry* entry{ nullptr }; // what the tooltip reads - none, a keyword
        // The text's own declaration the item stands for - null for a name from elsewhere.
        const Syntax::Declaration* declaration{ nullptr };
        // Whether the name is in force at that position of the text - everywhere, for a name
        // the text itself does not declare.
        [[nodiscard]] bool inForceAt(std::size_t pos) const;
    };

    using CompletionItems = std::vector<CompletionItem>;

    // The window a call's signature shows in, above the caret's line. See Controls#parametertooltip
    class ParameterTooltip : public WithTextLayout<FormControlBase>
    {
    public:
        using WithTextLayout<FormControlBase>::WithTextLayout;
        // Highlight the parameter for the current argument.
        void setCall(const Syntax::CompletionEntry&, const Syntax::SignatureParameters&,
            std::size_t argumentIndex);
    protected:
        // Asked no wider than a tooltip's line, so a long signature wraps rather than runs.
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions,
            const Text&) override;
    };

    using ParameterTooltipForm = Form<ParameterTooltip>;

    // Adds indentation, comment commands, completion and parameter hints to CodeView. See Controls
    export class CodeEditor : public CodeView
    {
    public:
        template<typename... Args>
        explicit CodeEditor(const CreateParams&, Args&&...);
    public:
        // The names the box completes to, held by whoever states them. None completes nothing.
        DECLARE_WRITABLE_PROPERTY(const Syntax::CompletionEntries*, completion, setCompletion,
            nullptr)
        // The title block the box completes keys and values in, held by whoever states it.
        DECLARE_WRITABLE_PROPERTY(const Syntax::TitleBlock*, titleBlock, setTitleBlock, nullptr)
        // What one level of indent is written as, where the text says nothing of its own.
        DECLARE_WRITABLE_PROPERTY(Syntax::IndentUnit, indentUnit, setIndentUnit,
            Syntax::IndentUnit{})
        // Whether the unit is read off each text the box is handed. See Controls#detectindent
        DECLARE_WRITABLE_PROPERTY(DetectIndent, detectIndent, setDetectIndent, DetectIndent::Yes)
    public:
        // States the list the box completes from, or none. Named, not copied: it outlives the box.
        void setCompletion(const Syntax::CompletionEntries*);
        // States the title block the box completes in, or none. Named, not copied, as the list is.
        void setTitleBlock(const Syntax::TitleBlock*);
        // Lists what the caret's place can complete to - Ctrl+Space. See Controls#completionlist
        void showCompletion();
        // Cancel pending completions and close the list.
        void hideList() override;
        // Show the current call's signature with Ctrl+Shift+Space. See Controls#parametertooltip
        void showParameterTooltip();
        // States the unit and ends detection: every indent the box writes is written in it.
        void setIndentUnit(const Syntax::IndentUnit&);
        // Yes reads the unit off the text the box holds now, and off every text handed whole.
        void setDetectIndent(DetectIndent);
        // Past the end while it takes typing - the last line goes up to where the next is written.
        [[nodiscard]] ScrollMetrics scrollMetrics() const override;
        // What the box writes a level as: what the text says where it is read, else the property.
        [[nodiscard]] Syntax::IndentUnit indentUnitInUse() const;
        void indentLines(); // moves the lines the selection reaches, or the caret's, one stop on
        // Moves the lines the selection reaches, or the caret's, one stop back.
        void outdentLines();
        // Places the lines the selection reaches, or every line, where the language places them.
        void reindentLines();
    protected:
        void updateSyntax(std::wstring_view text, const TextEdit* edit) const override;
        void textEdited() override;
        void caretMoved() override;
        void nestedKeyDown(KeyDownEvent&) override;
        void editModeCharPress(CharPressEvent&) override;
        // A paste of several lines moved as one block to where the language places it.
        void textPasted(const TextRange&) override;
        void adjustContextPopup(AdjustContextPopupEvent&) override;
        void foldsChanged() override;
    private:
        // A refresh can follow an open request before the layout settles.
        class PopupRequest
        {
        public:
            void post(CodeEditor& box, bool opening, void (CodeEditor::*update)(bool));
            void cancel();
            [[nodiscard]] bool pending() const { return m_layoutRequest.pending(); }
        private:
            LayoutRequest m_layoutRequest;
            bool m_openRequested{};
        };

        // The line the caret stands on, and where the caret stands in it.
        struct CaretLine
        {
            std::size_t lineIndex{ 0 };           // zero-based paragraph index
            std::size_t lineStartOffset{ 0 };     // offset in the document
            std::wstring_view text{};             // line without its newline
            std::size_t caretOffsetInLine{ 0 };   // zero-based offset within text
        };
    private:
        void updateDetectedIndent(std::wstring_view text) const;
        // Asks for the list to be brought up to the text, once the input that asked has been
        // delivered. Opening lists a name being typed; otherwise a list up is narrowed or taken
        // down, and none is put up.
        void updateCompletionLater(bool opening);
        // Lists what the caret's place names, or takes the list down. See Controls#completionlist
        void updateCompletion(bool opening);
        // The place the caret names on a line of the title block, where it names one.
        [[nodiscard]] std::optional<Syntax::TitleCompletionContext> titleCompletionContext(
            const CaretLine&) const;
        // Shows the rows the place takes under the name being written, or takes the list down.
        void showFilteredCompletions(CompletionScope, const Syntax::CompletionClasses& owners,
            const Syntax::CompletionNames& excludedNames, const CaretLine&, std::size_t wordStart);
        // Builds the items anew: the text's own declarations first, the nearest scope's ahead,
        // then the list's names, the keywords and the title block's by scope - each run in name
        // order under the language's case rule, a member once for every class stating it.
        void buildCompletionItems(const Syntax::Language&);
        // A matching member in the nearest class takes precedence. See Controls#completionlist
        void filterCompletionItems(const Syntax::Language&, CompletionScope,
            const Syntax::CompletionClasses& owners, std::wstring_view typedPrefix,
            std::size_t caret, const Syntax::CompletionNames& excludedNames);
        // The item's line: the part typed in the accent, the kind muted at the end, the tooltip.
        [[nodiscard]] static DropListItem completionListItem(const CompletionItem&,
            std::size_t typedPrefixLength);
        // Marks the completion items for rebuilding if the declarations change.
        void refreshDeclarationsIfNeeded();
        void configureCompletionList();
        // Puts the item's name in place of the name typed, in one edit, with the list down.
        void applyCompletion(const CompletionItem&);
        [[nodiscard]] bool isParameterTooltipVisible() const;
        // Asks for the tooltip to be brought up to the caret, once the input that asked has been
        // delivered. Opening shows the call the caret stands in; otherwise a tooltip up follows the
        // caret or comes down, and none is put up.
        void updateParameterTooltipLater(bool opening);
        // Shows the call the caret is in, or takes the tooltip down. See Controls#parametertooltip
        void updateParameterTooltip(bool opening);
        void hideParameterTooltip();
        // Makes the tooltip's window, on the first request.
        void ensureParameterTooltip();
        [[nodiscard]] CaretLine caretLine() const;
        [[nodiscard]] FloatRect popupAnchor(std::size_t caret, std::size_t start) const;
        void connectCodeActions();
        [[nodiscard]] std::wstring_view lineCommentMarker() const;
        void toggleComment();
        // The selection clamped to the text - select all states a length past its end.
        [[nodiscard]] TextRange selectedRange() const;
        // The lines as the indent is worked out over them, the line states in step with the text.
        [[nodiscard]] Syntax::IndentLines sourceLines() const;
        // Makes the indent edit a step, or part of the one before it, landing where it says.
        void applyIndentEdit(const std::optional<Syntax::IndentEdit>&, EditKind,
            const Text& stepName = {});
        // Tab indents selected lines or inserts blanks up to the next tab stop.
        void indentWithTab();
        void shiftIndentation(bool isOutdent);
        // What a step moving that many lines is called - Indent 3 lines.
        [[nodiscard]] static Text linesStepName(std::wstring_view verb, std::size_t lines);
        // Backspace at a caret in a line's indent takes it back to the previous stop. Answers
        // whether it did, which a single blank to take never needs.
        [[nodiscard]] bool unindentAtCaret();
        // Places the caret's line where its first word says, where that word has just been
        // finished - by the character before the caret, or by the caret itself.
        void realignFinishedWord(bool byCharacter);
        void indentAfterBreak(); // what a line break just typed goes on to do
    private:
        static constexpr float k_maxVisibleCompletionRows{ 10.0f };   // a longer list scrolls
        static constexpr float k_completionMinWidth{ 180.0f };
        CompletionItems m_completionItems{};   // what the list can show, built when stale
        std::vector<std::size_t> m_filteredCompletionIndices{};
        // The list asked for on a key, answered once the input that asked has been delivered.
        PopupRequest m_completionRequest{};
        // Explicit requests allow completion with an empty prefix.
        bool m_explicitCompletionRequested{ false };
        // Rebuild the items when the language, completion list or declarations change.
        mutable bool m_completionItemsStale{ true };
        // The names the text declares for itself, as the language read them when the list last
        // opened, and whether the text has changed since. See Controls#completionlist
        Syntax::Declarations m_declarations{};
        mutable bool m_declarationsStale{ true };
        // A completion command can consume the key before its queued character arrives.
        bool m_acceptNextChar{ true };
        // Applying a completion suppresses the refresh normally triggered by an edit.
        bool m_isApplyingCompletion{ false };
        // The tooltip, a window of its own over the box, shown while the caret stands in a call.
        std::optional<ParameterTooltipForm> m_parameterTooltip{};
        // The tooltip asked for on a key, answered once the input that asked has been delivered.
        PopupRequest m_parameterTooltipRequest{};
        // The unit the text read whole says it is indented in, where the box reads one.
        mutable std::optional<Syntax::IndentUnit> m_detectedIndentUnit{};
        // After Escape, the next Tab moves focus. Modifier keys preserve this setting.
        bool m_nextTabMovesFocus{ false };
        ScopedEventConnection m_formPositionChangeConnection{};
        ScopedEventConnection m_formFocusChangeConnection{};
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    CodeEditor::CodeEditor(const CreateParams& params, Args&&... args)
        :
        CodeView{ params, ReadOnly::No, std::forward<Args>(args)... },
        INIT_PROPERTY(completion),
        INIT_PROPERTY(titleBlock),
        INIT_PROPERTY(indentUnit),
        INIT_PROPERTY(detectIndent)
    {
        updateDetectedIndent(text().plainText());
        m_formPositionChangeConnection = form().onPositionChange(
            this, &CodeEditor::hideParameterTooltip);
        m_formFocusChangeConnection = form().onFocusChange([this](FormFocusChangeEvent&) {
            if (!form().window().isFocused())
            {
                hideList();
                hideParameterTooltip();
            }
        });
        if (m_completion || m_titleBlock)
            configureCompletionList();
        connectCodeActions();
    }
}
