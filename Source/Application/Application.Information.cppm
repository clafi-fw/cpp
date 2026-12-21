export module ClaFi.App.Information;

import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;

import ClaFi.StdLib;

namespace ClaFi
{
    export [[nodiscard]] Text builtWithClaFi();

    // How the host presents its Information page and keeps changes to update preferences.
    export struct InformationPageOptions
    {
        bool showThemeCompatibility{ true };
        bool savesSettingsOnAccept{ false };
        std::wstring_view automaticUpdateTooltip{ L"Check for updates on startup, at most once every 24 hours." };
    };

    // The backstage page naming the application, what it does and its framework. See Application
    export class InformationPage : public Controls::StackPanel
    {
    public:
        explicit InformationPage(const CreateParams&, const InformationPageOptions& = {});
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"InformationPage"; }
    private:
        void addUpdateRows(const InformationPageOptions&);
        void refreshUpdateRows();
    private:
        // Null where the check is not available, as are the three below.
        Controls::TextBox* m_updateStatusBox{ nullptr };
        Controls::Button* m_checkForUpdatesButton{ nullptr };
        Controls::CheckBox* m_checkAutomaticallyBox{ nullptr };
        Controls::TextBox* m_lastCheckAgeBox{ nullptr };
        // Dropped with the page - the check outlives it, on the application's context.
        ScopedEventConnection m_updateCheckConnection{};
    };
}
