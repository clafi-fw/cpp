export module PascalScripts_App.Consts;

import ClaFi.Documents.Folder;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ClaFi;

    // What the application is called - its title, its settings folder and its scripts folder.
    export constexpr std::wstring_view k_appName{ L"PascalScripts" };

    // Use this extension when Language.cfg omits it.
    // ScriptPage::updateDocumentText writes the editor contents to the Text field.
    export constexpr Documents::DocumentKind k_scriptKind{
        .extension = L".pas",
        .singularName = L"script",
        .pluralName = L"scripts",
        .defaultFileStem = L"New Script",
        .tabContentKey = L"Text"
    };
}
