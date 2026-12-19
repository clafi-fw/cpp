module ClaFi.Icons.MessageIcons;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Icons
{
    namespace
    {
        void appendError(Text& message, const std::error_code& error)
        {
            if (error)
                message << L" " << errorDescription(error);
        }
    }

    Text systemErrorText(const std::wstring_view operation, const std::error_code& error)
    {
        Text message = messageText(MessageIcon::Error, operation);
        appendError(message, error);
        return message;
    }

    Text fileErrorText(const std::wstring_view operation, const Text& file,
        const std::error_code& error, const MessageIcon icon, const std::wstring_view advice)
    {
        Text message = messageText(icon, operation);
        message << file << L".";
        if (!advice.empty())
            message << L" " << advice;
        appendError(message, error);
        return message;
    }
}
