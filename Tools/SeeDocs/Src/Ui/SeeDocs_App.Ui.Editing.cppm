export module SeeDocs_App.Ui.Editing;

import SeeDocs_App.Edits;
import SeeDocs_App.Pages;
import SeeDocs_App.Surface;

import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

// A page writes hints and footnotes through its project. See the README beside the project.
namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // The commands a page answers about the words they are raised on. Constructed before main,
    // so nothing here touches the platform, the theme or the text engine.
    namespace Actions
    {
        export extern Action editFootnote;
        export extern Action addFootnote;
        // Puts them in the application's scope, once, which is where F2 is looked up.
        export void registerAll();
    }

    // A footnote as its editor opens on it: the words, the section they are written into, and
    // what the editor says of that place - or why it cannot open.
    export struct FootnoteDraft
    {
        std::wstring text;   // one line per paragraph
        std::filesystem::path notePath;
        std::wstring sectionDescription;
        Reference reference;
        std::optional<NewFootnote> newFootnote{};
        std::wstring openError;
    };

    // What a page writes its words back through - whoever holds the surface it was built from.
    export class IPageWriter
    {
    public:
        virtual ~IPageWriter() = default;
        // True if the project can write a hint at this comment site.
        [[nodiscard]] virtual bool canWriteHint(const CommentSite&) const = 0;
        // Writes the hint into the comment the site names; the reason where it was refused.
        [[nodiscard]] virtual std::wstring writeHint(const CommentSite&,
            std::wstring_view hint) = 0;
        // Read the existing section from the note.
        [[nodiscard]] virtual FootnoteDraft loadFootnoteDraft(const Reference&) = 0;
        // Prepare an empty draft and choose where to insert the new section.
        [[nodiscard]] virtual FootnoteDraft createFootnoteDraft(const CommentSite&,
            const FootnoteHome&) = 0;
        // Writes the words into the draft's note; the reason where they were refused.
        [[nodiscard]] virtual std::wstring writeFootnote(const FootnoteDraft&,
            std::wstring_view text) = 0;
    };

    export template<std::derived_from<PromptBox> Box>
    class ProjectTextBox : public Box
    {
    public:
        template<typename... Args>
        explicit ProjectTextBox(const CreateParams&, Args&&...);
    public:
        void setSavedText(const Text& value);
    protected:
        void charPress(CharPressEvent&) override;
        void editModeLeft(bool accepted) override;
        [[nodiscard]] virtual bool saveText() = 0;
    private:
        void restoreSavedText();
    private:
        Text m_savedText{};
        bool m_hasRefusedEdit{ false };
    };

    export class HintBox : public ProjectTextBox<PromptBox>
    {
    public:
        template<typename... Args>
        explicit HintBox(const CreateParams&, Args&&...);
    public:
        void bindHintSource(IPageWriter&, const CommentSite&);
    protected:
        void editModeKeyDown(KeyDownEvent&) override;
        [[nodiscard]] bool saveText() override;
    private:
        IPageWriter* m_pageWriter{ nullptr };
        const CommentSite* m_site{ nullptr };
    };

    // One footnote on a page: its words as the page shows them, and while it is edited, its
    // markdown in their place with where it goes and the ways out - Escape or Cancel leaves it,
    // Ctrl+S or Save writes it.
    export class FootnoteSlot : public StackPanel
    {
    public:
        template<typename... Args>
        explicit FootnoteSlot(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] TextBox& renderedTextBox() const { return m_renderedTextBox; }
        [[nodiscard]] bool editing() const { return m_editing; }
        // Opens the editor on the draft in place of the words shown, or says why it cannot.
        void beginEditing(IPageWriter&, FootnoteDraft);
    protected:
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        void ensureEditor();
        void finishEditing(bool write);
        void showEditError(std::wstring_view reason);
    private:
        static constexpr float k_editorSpacing = 6.0f;
        static constexpr float k_editorPadding = 8.0f;
        static constexpr float k_barSpacing = 8.0f;

        IPageWriter* m_pageWriter{ nullptr };
        FootnoteDraft m_draft{};
        bool m_editing{ false };
        // At a list item's padding and radius, as the page's other boxes are.
        TextBox& m_renderedTextBox{ add<TextBox>(
            ReadOnly::Yes,
            EditModeSwitching::Yes,
            Radius{ styleMetrics(indices().listItem).radius },
            styleMetrics(indices().listItem).padding
        ) };
        StackPanel* m_editorPanel{ nullptr };
        TextBox* m_markdownBox{ nullptr };
        Label* m_statusLabel{ nullptr };
        Control* m_cancelButton{ nullptr };
        Control* m_saveButton{ nullptr };
    };


    //-------------------------------------------------------------------------


    template<std::derived_from<PromptBox> Box>
    template<typename... Args>
    ProjectTextBox<Box>::ProjectTextBox(const CreateParams& params, Args&&... args)
        :
        Box{ params, EditModeSwitching::Yes, std::forward<Args>(args)... }
    {
    }

    template<std::derived_from<PromptBox> Box>
    void ProjectTextBox<Box>::setSavedText(const Text& value)
    {
        // Saving another hint refreshes every box on the page.
        if (m_hasRefusedEdit && value == m_savedText)
            return;
        m_savedText = value;
        this->text() = value;
        m_hasRefusedEdit = false;
        this->setErrorMessage({});
    }

    template<std::derived_from<PromptBox> Box>
    void ProjectTextBox<Box>::charPress(CharPressEvent& event)
    {
        if (this->isInEditMode())
            Box::charPress(event);
    }

    template<std::derived_from<PromptBox> Box>
    void ProjectTextBox<Box>::editModeLeft(const bool accepted)
    {
        // The text at entry may be a refused draft. Use the saved value for Escape.
        Box::editModeLeft(true);
        m_hasRefusedEdit = false;
        if (this->readOnly() == ReadOnly::Yes || this->text() == m_savedText)
            return;
        if (!accepted)
        {
            restoreSavedText();
            return;
        }
        if (saveText())
        {
            m_savedText = this->text();
            return;
        }
        m_hasRefusedEdit = true;
        if (this->isFocused())
            this->setEditMode(EditMode::Yes);
    }

    // Replacement inherits the first character's style and link. Insert into an empty box
    // to keep the saved formatting and group both changes in one undo step.
    template<std::derived_from<PromptBox> Box>
    void ProjectTextBox<Box>::restoreSavedText()
    {
        const Text stepName = Text{ L"Cancel edit" };
        const std::size_t length = this->text().plainText().size();
        if (length)
            this->applyEdit({ 0, length }, Text{}, EditKind::Replace, stepName);
        if (!m_savedText.empty())
        {
            const EditKind kind = length ? EditKind::Automatic : EditKind::Replace;
            this->applyEdit({ 0, 0 }, m_savedText, kind, stepName);
        }
    }

    template<typename... Args>
    HintBox::HintBox(const CreateParams& params, Args&&... args)
        :
        ProjectTextBox{ params, ReadOnly::Yes, std::forward<Args>(args)... }
    {
    }

    template<typename... Args>
    FootnoteSlot::FootnoteSlot(const CreateParams& params, Args&&... args)
        :
        StackPanel{
            params,
            Orientation::Vertical,
            Spacing{ k_editorSpacing },
            std::forward<Args>(args)...
        }
    {
    }
}
