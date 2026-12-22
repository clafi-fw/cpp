module ClaFi.Controls.MessageBar;

import ClaFi.Icons.MessageIcons;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // MessageBar

    void MessageBar::setMessage(const MessageIcon icon, const Text& message)
    {
        m_icon = icon;
        m_callout = appContext().elements().indexOf(calloutElementOf(icon));
        const ButtonLayout layout = icon == MessageIcon::None
            ? ButtonLayout::TextOnly
            : ButtonLayout::IconLeft;
        setButtonLayout(layout);
        setDisplayText(message, InvalidationScope::Layout);
    }

    // The icon and answers take their share before the message wraps.
    ScaledSize MessageBar::measureText(AlignEvent& event, const ScaledSize maxDimensions,
        const Text& text)
    {
        return SplitButtonBase::measureText(event, maxDimensions, text);
    }

    // **The answers are laid out in the box the band placed them in.** SplitButtonBase places its
    // part without aligning it, and this part is a stack holding a button per answer.
    void MessageBar::alignContent(AlignEvent& event, const ScaledPosition position,
        ScaledSize& dimensions)
    {
        SplitButtonBase::alignContent(event, position, dimensions);
        if (shownSecondaryPart())
            alignControl(&m_answers, event, m_answers.topLeft(), m_answers.scaledSize());
    }

    void MessageBar::drawIcon(DrawIconEvent& event)
    {
        const DrawIconFunc painter = Icons::iconPainterOf(m_icon);
        if (painter)
            painter(event);
    }

    void MessageBar::adjustPaint(AdjustPaintEvent& event)
    {
        SplitButtonBase::adjustPaint(event);
        event.setColorRules(m_callout);
    }

    // The band runs down the left edge, as a callout's does.
    void MessageBar::paintFrame(PaintEvent& event)
    {
        SplitButtonBase::paintFrame(event);
        event.paintBand(RectSide::Left, event.bandRgb());
    }
}
