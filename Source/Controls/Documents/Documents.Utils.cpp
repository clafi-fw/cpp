module ClaFi.Documents.Utils;

import ClaFi.Browser.Consts;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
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
