export module ClaFi.Controls.CodeBlock;

import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.CodeView;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Props;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    export namespace ArticleElements
    {
        constexpr ElementId CodeBlock{ L"CodeBlock" };
    }

    // Code set apart from the prose around it, in a box of its own. See Controls#codeblock
    export class CodeBlock : public WithBody<PanelBase, CodeView>
    {
    public:
        template<typename... Args>
        explicit CodeBlock(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"CodeBlock"; }
    protected:
        void paintFrame(PaintEvent&) override;
    private:
        using Base = WithBody<PanelBase, CodeView>;
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    CodeBlock::CodeBlock(const CreateParams& params, Args&&... args)
        :
        Base{
            params,
            HostProps{
                ArticleElements::CodeBlock,
                std::forward<Args>(args)...
            },
            BodyProps{}
        }
    {
    }
}
