export module SeeDocs_App.Ui.ArticleEditor;

import ClaFi.Controls.Stack;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    export ClaFi::Controls::StackPanel& addArticleEditor(ClaFi::Controls::SingleSelectionStackView& parent,
        const std::filesystem::path& file, const ClaFi::StyleSheet& styles);
}
