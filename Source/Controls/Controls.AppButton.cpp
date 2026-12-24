module ClaFi.Controls.AppButton;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;

namespace ClaFi
{
    Action& appMenuAction()
    {
        static Action result{ Text{ L"Application menu" } };
        return result;
    }
}
