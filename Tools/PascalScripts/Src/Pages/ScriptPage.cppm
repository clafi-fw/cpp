export module PascalScripts_App.ScriptPage;

import PascalScripts_App.Language;
import PascalScripts_App.Scripts;

import ClaFi.Documents.Page;

import ClaFi.Controls.CodeEditor;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Languages;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export class ScriptEditor : public CodeEditor
    {
    public:
        using CodeEditor::CodeEditor;
    public:
        void replaceTitleBlock(std::size_t oldLength, std::wstring_view replacement,
            bool continueEdit = false);
    };

    // One script, edited in place: the box on the page, over the file the page stands for.
    export class ScriptPage : public Documents::DocumentPage
    {
    public:
        template<typename... Args>
        explicit ScriptPage(const CreateParams&, Args&&...);
    public:
        void restoreViewState() override;
        void setQuery(std::wstring_view);
        void selectMatchAtOrAfterOffset(std::size_t offset);
        [[nodiscard]] SearchResult& scriptMatches() { return m_scriptMatches; }
        [[nodiscard]] ScriptEditor& editor() { return m_scriptEditor; }
    private:
        // Every edit ends here: the tab node takes the text as it stands on screen.
        void updateDocumentText() const;
        [[nodiscard]] static Text formatCaretReadout(std::wstring positionText);
    private:
        static constexpr float k_caretReadoutWidth = 104.0f;
        static constexpr float k_caretReadoutFontSize = 11.0f;
        Searcher m_searcher{};   // what the search box holds, found in the script as typed
        // Both bars at all times: the corner the caret readout stands in shows only with both up.
        ScrollBox& m_scrollBox{ createBody<ScrollBox>(
            ScrollBars::Both
        ) };
        SearchResult m_scriptMatches{ m_searcher, m_scrollBox };
        // The script, read as Pascal.
        ScriptEditor& m_scriptEditor{ m_scrollBox.createBody<ScriptEditor>(
            Syntax::Languages::Pascal,
            Padding{ 12.0f }
        ) };
        Panel& m_caretPanel{ m_scrollBox.createCorner<Panel>() };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    ScriptPage::ScriptPage(const CreateParams& params, Args&&... args)
        :
        DocumentPage{ params, std::forward<Args>(args)... }
    {
        setCurrentItem(m_scriptEditor);
        // The folder the browser hands every page is the application's own, which is what
        // knows the language; the cast states that.
        const ScriptsFolder& scripts = static_cast<const ScriptsFolder&>(folder());
        m_scriptEditor.setCompletion(&scripts.language().completionEntries());
        m_scriptEditor.setTitleBlock(&scripts.language().titleBlock());
        // The box keeps the script's history, and the page's Undo and Redo walk it.
        setEditHistory(m_scriptEditor);
        m_scriptEditor.onTextEdit(this, &ScriptPage::updateDocumentText);
        m_caretPanel.createBody<CaretReadout>(m_scriptEditor,
            FixedWidth{ k_caretReadoutWidth }, formatCaretReadout);
    }
}
