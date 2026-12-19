export module ClaFi.Icons.PlusMark;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Icons
{
    export class PlusMark
    {
    public:
        void drawPlusOrMinus(bool plus);
        static DrawIconFunc drawInText;
        static void draw(DrawIconEvent&);
        static void drawWithInk(DrawIconEvent&, InkGrade);
    public:
        // The same fields as in the XMark
        Graphics::Canvas& canvas;
        FloatPoint center;
        float size;
        float lineWidth;
        Color color;
    };
}
