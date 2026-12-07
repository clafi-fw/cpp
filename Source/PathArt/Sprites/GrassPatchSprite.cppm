export module ClaFi.PathArt.GrassPatchSprite;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Types;

namespace ClaFi::PathArt
{
    // A clump of tall grass rooted on the origin, 33 units tall, bent `bladeLean` radians right.
    export void drawGrassPatch(const SceneFrame&, const GrassBladeColors&, float bladeLean);
}
