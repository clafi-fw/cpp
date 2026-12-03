export module ClaFi.Icons.InformationIcon;

import ClaFi.Icons.MessageBadge;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.InkWell;
import ClaFi.StdLib;

namespace ClaFi::Icons::InformationIcon
{
    using namespace ::ClaFi::Graphics;

    // A lower case i on a disc, in the theme's blueish hue - the hue QuestionIcon also carries,
    // the two being a notice and a question rather than two degrees of the same thing. The glyph
    // is the whole of what tells them apart, so neither may be reduced to its color.
    export void draw(DrawIconEvent&);

    // The same i in a hairline ring, for a place where the icons beside it are drawn as lines.
    export void drawRing(DrawIconEvent&);


    //-------------------------------------------------------------------------


    void draw(DrawIconEvent& event)
    {
        const MessageBadge::GlyphSlot glyph = MessageBadge::drawDisc(event, InkWell::Blue);

        // The tittle first, then the stem: the gap between them is what says i rather than
        // exclamation, and it is the first thing to close up as the badge shrinks, so it is the
        // measurement that decides both.
        event.canvas().fillCircle(glyph.at(0.5f, 0.275f), glyph.dotRadius(), glyph.color);

        PixelPath path;
        path.moveTo(glyph.at(0.5f, 0.420f));
        path.lineTo(glyph.at(0.5f, 0.745f));
        event.canvas().drawPath(path, { PathDrawLayer::Stroke(glyph.color, glyph.strokeWidth) });
    }

    void drawRing(DrawIconEvent& event)
    {
        const float strokeWidth = event.scaledStrokeWidth(Thickness::Thin);
        const FloatRect& iconRect = event.iconRect();
        const float size = std::min(iconRect.width(), iconRect.height()) - strokeWidth;
        const FloatRect box = iconRect.centerRect(size);
        const Color ink = event.textRgb(InkGrade::Strong);
        Canvas& canvas = event.canvas();

        canvas.drawCircle(event.iconCenter(), size * 0.5f, ink, strokeWidth);

        // The glyph is the disc's, set inside the ring: the tittle, then the stem below it.
        const FloatPoint center = box.center();
        canvas.fillCircle({ center.x, box.top + size * 0.310f }, size * 0.045f, ink);
        canvas.drawLine(
            { center.x, box.top + size * 0.430f },
            { center.x, box.top + size * 0.730f },
            ink,
            strokeWidth);
    }

}
