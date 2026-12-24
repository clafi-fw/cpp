module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.CodeView;

import ClaFi.Controls.FoldingTextBox;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Lines;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    export class CodeView;

    // Ask OnDetectLanguage for the language of each new text. See Controls
    export enum class DetectLanguage
    {
        No,
        Yes
    };

    // Draw vertical guides between the ends of source blocks. See Controls#indentguides
    export enum class IndentGuides
    {
        No,
        Yes
    };

    // Set language to color the supplied text. See Controls
    export struct DetectLanguageEvent : public EventOf<const CodeView>
    {
        DetectLanguageEvent(const CodeView&, std::wstring_view wholeText);
        std::wstring_view text;        // the whole text, plain
        Syntax::Language language{};   // the answer, or none, which leaves the text plain
    };

    // Displays source code with syntax coloring and folding. Read-only by default. See Controls
    export class CodeView : public FoldingTextBox, private ColorOverlay
    {
    public:
        template<typename... Args>
        explicit CodeView(const CreateParams&, Args&&...);
    public:
        // The default language leaves the text uncolored.
        DECLARE_WRITABLE_PROPERTY(Syntax::Language, language, setLanguage, Syntax::Language{})
        // The ink for each token kind.
        DECLARE_REF_PROPERTY(Syntax::Inks, inks, Syntax::defaultInks())
        // Use OnDetectLanguage to select the language for each new text.
        DECLARE_WRITABLE_PROPERTY(DetectLanguage, detectLanguage, setDetectLanguage, DetectLanguage::No)
        // Show a guide for each source block. See Controls#indentguides
        DECLARE_WRITABLE_PROPERTY(IndentGuides, indentGuides, setIndentGuides, IndentGuides::Yes)
    public:
        // Raised for the whole text when language detection is enabled. See Controls
        DECLARE_EVENT(DetectLanguageEvent, OnDetectLanguage, onDetectLanguage)
    public:
        // Disable detection and read the text in the specified language.
        void setLanguage(const Syntax::Language&);
        // Enabling detection also requests the language of the current text.
        void setDetectLanguage(DetectLanguage);
        void setIndentGuides(IndentGuides);
    protected:
        void layoutTextChanged(const Text&, const TextEdit*) const override;
        // A null edit replaces the entire text or changes its language.
        virtual void updateSyntax(std::wstring_view text, const TextEdit* edit) const;
        // Home moves to the first nonblank character, then to the start of the line.
        [[nodiscard]] std::size_t rowHome(CaretHit) const override;
        // The text read for folding, with the displayed text's offsets and line breaks.
        [[nodiscard]] virtual std::wstring_view foldingText() const;
        [[nodiscard]] const FoldBlocks& foldBlocks() const override;
        [[nodiscard]] std::wstring foldClosingTag(const FoldBlock&) const override;
        void paintBehindText(PaintEvent&, TextLayout&, FloatPoint origin) override;
    protected:
        // The editor reads the same line states and reuses the same token buffer as the view.
        mutable Syntax::LineStates m_lineStates;
        mutable Syntax::Tokens m_lineTokens;
    private:
        void paragraphColors(std::size_t paragraph, std::wstring_view paragraphText,
            std::vector<ColorSpan>& out) const override;
    private:
        mutable Syntax::SourceBlocks m_sourceBlocks{};
        mutable Syntax::ParentBlocksByClosingLine m_parentBlocksByClosingLine{};
        mutable bool m_isSourceBlockCacheStale{ true };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    CodeView::CodeView(const CreateParams& params, Args&&... args)
        :
        FoldingTextBox{
            params,
            GutterStyle::Divided,
            ReadOnly::Yes,
            WordWrap::No,
            TextFormat{ TextStyles::Code },
            std::forward<Args>(args)...
        },
        INIT_PROPERTY(language),
        INIT_PROPERTY(inks),
        INIT_PROPERTY(detectLanguage),
        INIT_PROPERTY(indentGuides)
    {
        m_layout.setColorOverlay(this);
        CodeView::updateSyntax(text().plainText(), nullptr);
    }
}
