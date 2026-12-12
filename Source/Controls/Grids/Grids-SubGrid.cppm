export module ClaFi.Controls.Grids :SubGrid;

import :GridBase;

namespace ClaFi::Controls::Grids
{
    // Only the outer grid applies the Grid style. The body inherits its surface. See Grids
    export class SubGrid : public GridBase
    {
    public:
        using GridBase::GridBase;
    };
}
