module ClaFi.Icons.Magnifier;

import ClaFi.Icons.PlusMark;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Icons::Magnifier
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        // The shape in units of the lens radius. The ring is stroked on the radius itself.
        constexpr float k_strokeRatio = 0.287f;
        constexpr float k_handleWidthShare = 0.9f; // of the ring's band
        constexpr float k_handleCornerShare = 0.23f; // of the handle's width, rounding its flat end
        // On the ring's center line, so the near end stays under the band however the two round.
        constexpr float k_handleFrom = 1.0f;
        constexpr float k_handleTo = 1.85f;
        // Down and to the right, 22.6 degrees off vertical.
        constexpr FloatPoint k_handleDirection{ 0.3836f, 0.9235f };

        // The outline's box in lens radii, measured from the lens center.
        // Include the halo and the outer corners of the handle before rounding.
        [[nodiscard]] FloatRect extentOf(Halo halo);
        [[nodiscard]] PixelPath handleOutline(FloatPoint center, float radius, float strokeWidth);
    }

    void draw(DrawIconEvent& event, Lens lens, Handle handle, Halo halo)
    {
        drawIn(event, event.iconRect(), lens, handle, halo);
    }

    void drawIn(DrawIconEvent& event, const FloatRect& bounds, Lens lens, Handle handle,
        Halo halo)
    {
        const bool withHalo = halo == Halo::Yes;

        // The band comes out of the same budget the lens is sized from, so asking for one shrinks
        // the glass instead of spilling it past the rect the caller reserved.
        const FloatRect extent = extentOf(halo);
        const float radius = std::min(bounds.width() / extent.width(),
            bounds.height() / extent.height());
        const float strokeWidth = event.scaledStrokeWidth(Thickness::Thin);
        const float haloWidth = withHalo ? strokeWidth : 0.0f;

        // Center the whole icon when it has a handle. The lens radius stays the same.
        const FloatPoint middle = bounds.center();
        const FloatPoint center = handle == Handle::Yes
            ? middle - extent.center() * radius : middle;

        Canvas& canvas = event.canvas();
        const Color ink = event.textRgb(InkGrade::Strongest);
        // The glass is the form's surface rather than this control's, so the lens reads as a
        // hole through whatever it is lying on - and it is the same color the separating band is
        // painted in, which is why one fill does both jobs below. That makes it a color of the
        // icon's own as far as the event is concerned - no theme faded it on the way in - so it
        // goes through the fade by hand, and so does the mark derived from it.
        const Color rootSurface = event.bakedColors().rootSurface().toColor();
        const Color surface = event.applyDisabledFactor(rootSurface);

        const PixelPath handlePath = handleOutline(center, radius, strokeWidth);

        // The band first, as one silhouette: the handle's outline stroked twice the halo wide, then
        // the disc over it. Both are the same color, so the disc doubles as the glass and the
        // whole outline comes out as one shape rather than two overlapping halos.
        if (handle == Handle::Yes && withHalo)
            canvas.drawPath(handlePath, surface, haloWidth * 2.0f);

        canvas.fillCircle(center, radius + haloWidth, surface);

        // After the glass, so it butts into the ring instead of crossing the lens.
        if (handle == Handle::Yes)
            canvas.fillPath(handlePath, ink);

        canvas.drawCircle(center, radius, ink, strokeWidth);

        if (lens == Lens::Empty)
            return;

        PlusMark mark{
            .canvas = canvas,
            .center = center,
            .size = radius * 1.32f,
            .lineWidth = event.scaledStrokeWidth(Thickness::Regular),
            .color = event.accentRgb(InkGrade::Strongest)
        };
        mark.drawPlusOrMinus(lens == Lens::Plus);
    }

    FloatRect rectForLensRadius(FloatPoint center, float lensRadius)
    {
        const FloatRect extent = extentOf(Halo::No);
        return FloatRect::FromCenter(center, extent.dimensions() * lensRadius * 0.5f);
    }

    namespace
    {
        FloatRect extentOf(Halo halo)
        {
            const float lens = 1.0f + k_strokeRatio * 0.5f;
            const float halfWidth = k_strokeRatio * k_handleWidthShare * 0.5f;
            const auto [endX, endY] = k_handleDirection * k_handleTo;
            const float acrossX = -k_handleDirection.y * halfWidth;
            const float acrossY = k_handleDirection.x * halfWidth;
            const float band = halo == Halo::Yes ? k_strokeRatio : 0.0f;

            return {
                std::min({ -lens, endX + acrossX, endX - acrossX }) - band,
                std::min({ -lens, endY + acrossY, endY - acrossY }) - band,
                std::max({ lens, endX + acrossX, endX - acrossX }) + band,
                std::max({ lens, endY + acrossY, endY - acrossY }) + band
            };
        }

        PixelPath handleOutline(FloatPoint center, float radius, float strokeWidth)
        {
            const float width = strokeWidth * k_handleWidthShare;
            const FloatPoint across = {
                -k_handleDirection.y * width * 0.5f,
                k_handleDirection.x * width * 0.5f
            };
            const FloatPoint from = center + k_handleDirection * radius * k_handleFrom;
            const FloatPoint to = center + k_handleDirection * radius * k_handleTo;
            const std::array<FloatPoint, 4> corners = {
                from + across,
                to + across,
                to - across,
                from - across
            };

            PixelPath outline;
            outline.addRoundedPolygon(corners, width * k_handleCornerShare);
            return outline;
        }
    }

}
