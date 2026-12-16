module;
#include "Windows.Headers.h"
module ClaFi.Platform.Windows.Window;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Windows
{
    FloatRect heldWithin(FloatRect rect, const FloatRect& screenArea)
    {
        // clampTo preserves the size even when the work area cannot hold it.
        if (rect.width() > screenArea.width())
        {
            rect.right = rect.left + screenArea.width();
        }
        if (rect.height() > screenArea.height())
        {
            rect.bottom = rect.top + screenArea.height();
        }
        rect.clampTo(screenArea);
        return rect;
    }

    IntRect withRing(IntRect geometry, const FrameMargins band)
    {
        geometry.left -= band.left;
        geometry.top -= band.top;
        geometry.right += band.right;
        geometry.bottom += band.bottom;
        return geometry;
    }

    IntRect withoutRing(IntRect windowRect, const FrameMargins band)
    {
        windowRect.left += band.left;
        windowRect.top += band.top;
        windowRect.right -= band.right;
        windowRect.bottom -= band.bottom;
        return windowRect;
    }

    namespace
    {
        // The system sizes a maximized window past the work area by its resize borders.
        [[nodiscard]] IntRect maximizedBounds(const IntRect& workArea, const UINT dpi)
        {
            const int padding = ::GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            return workArea.inflated(
                ::GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + padding,
                ::GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + padding);
        }
    }

    IntRect Window::boundsForDisplay(const IntRect& current)
    {
        const HMONITOR monitor = ::MonitorFromWindow(handle(), MONITOR_DEFAULTTONEAREST);
        MONITORINFO info = {};
        info.cbSize = sizeof info;
        if (!::GetMonitorInfoW(monitor, &info))
        {
            return current;
        }

        const IntRect& workArea = reinterpret_cast<const IntRect&>(info.rcWork);
        const FloatRect screenArea = {
            workArea.toFloat(),
            -std::round(m_unscaledScreenMargin * scaleFactor())
        };
        if (screenArea.empty())
        {
            return current;
        }

        if (m_fullscreenReturn)
        {
            FullscreenReturn& saved = *m_fullscreenReturn;
            IntRect& geometry = saved.placement.geometry;
            geometry = heldWithin(geometry.toFloat(), screenArea).toInt();
            saved.bounds = saved.placement.maximized
                ? maximizedBounds(workArea, ::GetDpiForWindow(handle()))
                : withRing(geometry, normalRing());
            return reinterpret_cast<const IntRect&>(info.rcMonitor);
        }
        if (::IsZoomed(handle()))
        {
            return maximizedBounds(workArea, ::GetDpiForWindow(handle()));
        }
        if (isArranged())
        {
            // A snapped window uses the whole tile, including the edges of the work area.
            return heldWithin(current.toFloat(), workArea.toFloat()).toInt();
        }
        const FrameMargins band = ring();
        const IntRect geometry = withoutRing(current, band);
        return withRing(heldWithin(geometry.toFloat(), screenArea).toInt(), band);
    }
}
