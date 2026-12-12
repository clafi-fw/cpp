module ClaFi.Application.ThemesManager_Elements;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.StdLib;

namespace ClaFi
{
    ElementTable applicationElements(ElementDeclarationList declarations)
    {
        const ElementDeclarationList bricks{
#include "ClaFi.BrickElements.h"
        };
        declarations.insert(declarations.end(), bricks.begin(), bricks.end());
        return ElementTable{ k_uiElements, declarations };
    }
}
