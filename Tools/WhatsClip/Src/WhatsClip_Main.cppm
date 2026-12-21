export module ClaFi.Tools.WhatsClip.Main;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.Controls.AppButton;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.Panel;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.App.ApplicationProperties;

import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace Controls;

    export [[nodiscard]] Dom::Dt::Section rootConfigBlueprint();
    export [[nodiscard]] ApplicationProperties applicationParams();

    class ClipboardTabs : public TabbedBox
    {
    public:
        explicit ClipboardTabs(const CreateParams&);
    protected:
        void adjustChildPaint(AdjustPaintEvent&) override;
    private:
        Splitter& m_sidebarSplitter;
    };

    export class MainForm : public WithBody<Panel, ClipboardTabs>
    {
    public:
        MainForm(const CreateParams& params, TextPageOptions textOptions);
        ~MainForm() override;
    private:
        class ClipboardViewer;
    private:
        DialogTitle& m_titleBar;
        AppButton& m_appButton;
        std::unique_ptr<ClipboardViewer> m_clipboardViewer{};
        ScopedEventConnection m_clipboardChangeConnection{};
    };
}
