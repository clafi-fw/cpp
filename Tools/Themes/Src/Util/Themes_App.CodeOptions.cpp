module Themes_App.CodeOptions;

import Themes_App.Consts;
import Themes_App.ThemeToCppCode;

import ClaFi.Dom;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.TextEngine.Text;

import ClaFi.StdLib;

namespace Themes_App::CodeOptions
{
    using namespace ClaFi;

    // **These are constructed before main**, so nothing built here may touch the platform, the
    // theme or the text engine - none of them exists yet. A Text is a string and its runs, and
    // an EventComponent connects its handlers into a map of its own, so both are safe; anything
    // added to an action below has to answer the same question.

    namespace
    {
        CodeContent s_content{ CodeContent::Full };

        // A click writes through the form it arrived on: an action answering for itself is handed
        // no control, and the form is the one thing both events of a click carry.
        void setContent(CodeContent value, FormBase& form)
        {
            s_content = value;
            (form.appContext().config() / k_codeContentAttrName).set(value);
            // Two commands state one answer, so the one that lost the mark has to be asked again
            // as much as the one that took it. Asking an action refreshes every presenter of it,
            // on every page and in every tab.
            Action::invalidateAll({ onlyDifferences, full });
        }

        [[nodiscard]] Action contentAction(const std::wstring_view caption, const CodeContent value)
        {
            return Action{
                Text{ caption },
                Action::OnGetState{ [value](GetActionStateEvent& event) {
                    event.claim({ .selected = s_content == value });
                } },
                Action::OnClick{ [value](ActionClickEvent& event) {
                    setContent(value, event.form);
                } }
            };
        }
    }

    CodeContent content()
    {
        return s_content;
    }

    void restore(const Dom::Section& appConfig)
    {
        s_content = (appConfig / k_codeContentAttrName).get<CodeContent>();
    }

    Action onlyDifferences{ contentAction(L"Only differences", CodeContent::Differences) };
    Action full{ contentAction(L"Full", CodeContent::Full) };
}
