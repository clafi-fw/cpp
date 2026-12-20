export module ClaFi.Icons.Magnifier;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Icons::Magnifier
{
    // What the lens holds.
    export enum class Lens
    {
        Empty,
        Plus,
        Minus
    };

    // Whether the magnifier is drawn with its handle.
    export enum class Handle
    {
        No,
        Yes
    };

    // A band of theme surface round the outside, so the glass reads as lying on top. See Icons
    export enum class Halo
    {
        No,
        Yes
    };

    // A magnifier filling the icon rect.
    export void draw(DrawIconEvent& event, Lens lens = Lens::Empty, Handle handle = Handle::Yes,
        Halo halo = Halo::No);
    // A magnifier in the given bounds, for example on top of another icon.
    export void drawIn(DrawIconEvent& event, const FloatRect& bounds, Lens lens = Lens::Empty,
        Handle handle = Handle::Yes, Halo halo = Halo::No);
    // The bounds include the handle and exclude the halo.
    export FloatRect rectForLensRadius(FloatPoint center, float lensRadius);
}
