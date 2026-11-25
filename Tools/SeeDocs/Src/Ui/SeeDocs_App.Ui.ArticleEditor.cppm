export module SeeDocs_App.Ui.ArticleEditor;

import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    // The whole article shares one caret, selection and undo history.
    export class ArticleEditor : public ClaFi::Controls::TextBox
    {
    public:
        explicit ArticleEditor(const ClaFi::CreateParams&, const ClaFi::Text&);
        std::wstring_view diagnosticText() const override { return L"ArticleEditor"; }
        void toggleBold();
        void toggleItalic();
        [[nodiscard]] std::wstring currentStyle() const;
        void previewStyle(std::wstring_view name);
        void clearStylePreview();
        void applyStyle(std::wstring_view name);
    protected:
        void adjustText(ClaFi::AdjustTextEvent&) const override;
        void editModeKeyDown(ClaFi::KeyDownEvent&) override;
        void charPress(ClaFi::CharPressEvent&) override;
        void caretMoved() override;
        void textEdited() override;
    private:
        template<typename Value>
        void toggle(std::optional<Value> ClaFi::TextStyle::*, Value enabled, Value normal);
        [[nodiscard]] ClaFi::TextRange formatRange() const;
        void format(const ClaFi::TextLayer&);
    private:
        std::optional<ClaFi::Text> m_preview{};
        ClaFi::TextLayer m_typing{};
        std::optional<std::size_t> m_typingAt{};
    };

    export ClaFi::Controls::StackPanel& addArticleEditor(ClaFi::Controls::SingleSelectionStackView&,
        ClaFi::Controls::Panel& header, const std::filesystem::path&, const ClaFi::StyleSheet&);
}
