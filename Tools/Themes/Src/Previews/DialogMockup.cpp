module Themes_App.DialogMockup;

import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    // Read off the control, which holds the theme the panel reset the paint to.
    void standOnBareColor(AdjustPaintEvent& event)
    {
        const BakedColors& colors = event.control().bakedColors();
        event.setSurfaceHsl(colors.rootSurface());
        event.setTextHsl(colors.rootText());
    }

    DialogMockup::DialogMockup(const CreateParams& params, const std::wstring_view title,
        const WindowFocus focus)
        :
        WithBody{
            params,
            HostProps{
                Elements::Dialog
            },
            BodyProps{
                Orientation::Vertical,
                Padding{ 14.0f, 12.0f },
                Spacing{ 14.0f }
            }
        },
        m_windowFocusedFactor{ focus == WindowFocus::Focused ? 1.0f : 0.0f }
    {
        m_title.text() = Text{ title };
        // As DialogTitle paints itself.
        m_title.onAdjustPaint([](AdjustPaintEvent& event) {
            event.setWindowSelectedAmount(1.0f);
        });
    }

    // **A window draws its border around its root**, and a mockup draws it inside its own bounds,
    // so the content stands in by the border's width on top of the padding a root has.
    void DialogMockup::adjustMetrics(AdjustMetricsEvent& event) const
    {
        Panel::adjustMetrics(event);
        const float border = strokeWidth(event.metrics.border);
        event.metrics.padding.x += border;
        event.metrics.padding.y += border;
    }

    void DialogMockup::adjustPaint(AdjustPaintEvent& event)
    {
        Panel::adjustPaint(event);
        standOnBareColor(event);
        event.setWindowFocusedFactor(m_windowFocusedFactor);
    }

    void DialogMockup::drawMinimizeMark(DrawIconEvent& event)
    {
        const FloatRect& iconRect = event.iconRect();
        const float centerY = iconRect.centerY();
        event.canvas().drawLine(
            { iconRect.left, centerY },
            { iconRect.right, centerY },
            event.textRgb(InkGrade::Strongest),
            event.scaleF(1.0f)
        );
    }

    void DialogMockup::drawMaximizeMark(DrawIconEvent& event)
    {
        const float radius = event.scale(2.0f);
        event.canvas().drawRoundedRectangle(
            event.iconRect(),
            radius,
            radius,
            event.textRgb(InkGrade::Strongest),
            event.scale(1.0f)
        );
    }
}
