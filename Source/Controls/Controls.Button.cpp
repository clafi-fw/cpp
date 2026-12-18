module ClaFi.Controls.Button;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

namespace ClaFi::Controls
{
    DrawTextResult LinkButton::drawText(PaintEvent& event, const FloatRect& textBounds,
        const Text& text)
    {
        ControlPaintContext context = event.controlContext();
        {
            const ScopedPushPop<float> enabled{ context.disabledAmount, 0.0f };
            context.textHsl = context.inkHsl(k_linkInk);
        }
        const TextRange underline = event.hotFactor() > 0.0f
            ? TextRange{ 0, text.plainText().size() }
            : TextRange{};
        return textEngine().drawText(
            context,
            textBounds,
            text,
            textAnchor(),
            editProps(),
            wordWrap(),
            textFormat(),
            underline
        );
    }
}
