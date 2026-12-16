export module ClaFi.Controls.Label;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // A text label.
    export class Label : public ButtonBase
    {
    public:
        template<typename... Args>
        Label(const CreateParams& params, Args&&...);
    };

    // A label that keeps its own text layout and handles clicks on links.
    export class LabelWithTextLayout : public WithTextLayout<Label>
    {
        using WithTextLayout::WithTextLayout;
    };

    // A label that lets the user drag the window by its title.
    export class DialogCaption : public Label
    {
    public:
        using Label::Label;
    protected:
        void hitTest(HitTestEvent& event) const override { event.zone = HitTest::Title; }
    };

    //-------------------------------------------------------------------------


    template<typename ...Args>
    Label::Label(const CreateParams& params, Args&&... args)
        :
        ButtonBase{ params, std::forward<Args>(args)...}
    {
    }
}
