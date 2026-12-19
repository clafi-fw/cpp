module ClaFi.Documents.Utils;

import ClaFi.Browser.Consts;
import ClaFi.Icons.MessageIcons;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
    Text trashErrorText(const std::wstring_view operation, const Text& link,
        const std::error_code& error, const std::wstring_view nativeMessage)
    {
        const Text target{ link, L" ", k_trashDestination };
        if (nativeMessage.empty())
            return Icons::fileErrorText(operation, target, error);
        return Icons::fileErrorText(operation, target, {}, MessageIcon::Error, nativeMessage);
    }

    Text documentInQuestionText(const std::wstring_view subject)
    {
        Text result{};
        result << ColoredText{ InkWell::spotInk(), subject };
        return result;
    }

    std::wstring pagePathOfDocument(const std::wstring_view fileName)
    {
        if (fileName.empty())
            return {};
        return std::wstring{ Browser::ConfigNames::HomePath }.append(fileName);
    }

    std::wstring fileNameOfPage(const std::wstring_view pagePath)
    {
        return std::filesystem::path{ pagePath }.filename().wstring();
    }
}
