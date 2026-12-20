module;
#include "Windows.Headers.h"
export module ClaFi.Platform.Windows.FormWindow;

import ClaFi.Platform.Windows.Window;
import ClaFi.Platform.Windows.Composition;
import ClaFi.Platform.Windows.ShadowWindow;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Windows
{
    export struct DisplayInfo
    {
        std::wstring id{};
        std::wstring deviceName{};
        std::wstring model{};
        IntRect bounds{};
        bool primary{};
        double refreshHz{};
        bool operator==(const DisplayInfo&) const = default;
    };

    export using Displays = std::vector<DisplayInfo>;

    // One entry per desktop monitor, sorted by position. See Platform
    export [[nodiscard]] Displays connectedDisplays();
    export [[nodiscard]] DisplayInfo displayInfo(HMONITOR monitor, std::error_code& error);

    // Changes to the window's monitor or the desktop displays. See Platform#displaychangeevent
    export struct DisplayChangeEvent : public Event
    {
        bool monitorChanged{};
        bool configurationChanged{};
    };

    export class FormWindow : public Window
    {
    public:
        FormWindow(WindowsManager& owner, IForm&, WindowRole, IForm* parentForm);
        ~FormWindow() override;
    public:
        void enableFileDrops() override;
        void beginFileDrag(const FileDragEvent&, InputStamp) override;
        void show() override;
        void update() override;
        void setFrame(const WindowFrame&) override;
        // A dialog the user stops sizing loses its ring, and gets it back with a range to size in.
        void setSizeRange(ScaledSize minSize, ScaledSize maxSize) override;
        void invalidateRect(const IntRect*) override;
        ColorByte alpha() override;
        void setAlpha(ColorByte) override;
        [[nodiscard]] static double monitorRefreshRate(HMONITOR);
        // Coalesces display changes on the UI thread. See Platform#displaychangeevent
        EventConnection onDisplayChange(std::function<void(DisplayChangeEvent&)> handler);
    protected:
        void setStoredBounds(const IntRect& value) override;
        [[nodiscard]] IntRect statedBounds() const override { return m_statedBounds; }
        LRESULT getBorderSizingHitTest(IntPoint mp);
        void wndProc(WinApiMsg& msg) override;
        virtual void focusChanged() override;
        void fullscreenChanged(const IntRect& nextBounds) override;
    private:
        class DisplayObserver;
        enum class DisplayUpdate
        {
            Fit,
            Position,
            Configuration,
            Devices
        };
    private:
        class FileDropTarget;
        [[nodiscard]] bool handlingFileDrop() const;
        void revokeFileDrops();
        static bool isSystemHitTest(WPARAM);
        static bool isFrameHitTest(WPARAM);
        void dwmEnableDarkMode();
        // DWM draws nothing around the window: no shadow, no rounding, no border line. The form
        // draws all three. Stated at the first show and not in the constructor: changing the
        // rendering policy recalculates the frame, and the WM_WINDOWPOSCHANGED that reaches the
        // form from inside its own construction finds a form with no content yet.
        void dwmDisableFrame();
        // Whether this press is the third of one run of clicks. Windows counts to two: it reports
        // the second press as WM_LBUTTONDBLCLK and every press after it as another
        // WM_LBUTTONDOWN, so the third is recognized here or nowhere. Answering ends the run
        // either way, so a fourth press starts a new one and the count never runs past three.
        [[nodiscard]] bool takeTripleClick(IntPoint mousePos);
        // A point in the client area, in the form's surface.
        [[nodiscard]] IntPoint toSurface(IntPoint clientPoint) const;
        [[nodiscard]] IntPoint screenToClient(IntPoint screenPoint) const;
        [[nodiscard]] FloatPoint screenToSurface(IntPoint screenPoint) const;
        // The client area as a rect in the form's surface.
        [[nodiscard]] IntRect clientArea() const;
        // **The frame changed under the window** - a new design, or a ring come or gone. A window
        // not shown keeps it for the show; a shown one moves its rect by what the ring did, so the
        // geometry stays where it is, and tells the form.
        void restateFrame(const FrameMargins& ringBefore);
        // **The design changed under a window of the same size** - a theme switch, a scale. The
        // ring moves the window rect so the geometry stays where it is; anything else is a resize
        // the form is told of directly.
        void reframe();
        // Where the shadow window stands and whether it shows, from the window rect given or the
        // current one. Called on every move and on every change of state.
        void syncShadow(const IntRect* windowRect);
        // The frame's dirty rect to the window through its presenter - from the bitmap when the
        // backend handed one back, from the presenter's frame texture otherwise - and the shadow
        // window filled again where the rect reaches the margins.
        void present(const Graphics::Bitmap*, const IntRect& dirty);
        void paint();
        // The form laid out, painted, presented and shadowed for the rect the window takes next.
        void stateBounds(const IntRect&);
        void schedulePaint();
        void displayBroadcast(const WinApiMsg&);
        void scheduleDisplayUpdate(DisplayUpdate);
        void applyDisplayUpdate();
        void fitToDisplay();
    private:
        // **What the form has invalidated since the last paint**, in the surface: one rect, or the
        // whole of it after a size, a frame or a whole invalidation. The window's own record -
        // see invalidateRect.
        static constexpr UINT k_paintMessage = WM_APP + 1;
        static constexpr UINT k_displayUpdateMessage = WM_APP + 2;
        IForm& m_form;
        FileDropTarget* m_fileTarget{};
        bool m_fileDropPopup{};
        bool m_rightCaptured{};
        bool m_lockDpiChange{ false };
        bool m_inSizeMove{};
        std::unique_ptr<DisplayObserver> m_displayObserver;
        bool m_displayUpdatePosted{};
        bool m_displayFitPending{};
        bool m_fitOnRestore{};
        // Where and when the run's second press landed. A third press counts only while it is
        // inside the system's double click time and drag box measured from that point, which are
        // the same two limits Windows itself applied to the second.
        bool m_doubleClickPending{ false };
        LONG m_doubleClickTime{ 0 };
        IntPoint m_doubleClickPos{};
        // A right press landed on the caption; the release over it is the window menu's.
        bool m_captionRightPressed{ false };
        bool m_keyDownHandled{ false };   // the last key down was answered, and so is its char
        std::unique_ptr<CompositionPresenter> m_presenter;
        // A resize step has gone out and the compositor has not shown it yet; the posted paint
        // waits until it has - see WM_SIZE.
        bool m_awaitComposition{ false };
        std::unique_ptr<ShadowWindow> m_shadow;
        ColorByte m_alpha{ 255 };
        bool m_dwmFrameDisabled{ false };
        // The design changed while the window was not shown; the show tells the form.
        bool m_frameStale{ false };
        // The rect the surface is laid out for: the window's own, or the one it is about to take.
        IntRect m_statedBounds{};
        IntRect m_surfaceDirty{};
        bool m_surfaceWholeDirty{ true };
        bool m_paintScheduled{ false };
    };

}
