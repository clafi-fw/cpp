module;
#include "Windows.Headers.h"
#include <dbt.h>
#include <initguid.h>
#include <ntddvdeo.h>
module ClaFi.Platform.Windows.FormWindow;

import ClaFi.Platform.Windows.Diagnostic;
import ClaFi.App.WindowApplication;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine;
import ClaFi.Diagnostic.Options;
import ClaFi.Core.Context.FormContext;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Windows
{
    namespace
    {
        struct Enumeration
        {
            Displays displays{};
            std::exception_ptr error{};
        };

        [[nodiscard]] DisplayInfo readDisplay(const HMONITOR monitor, std::error_code& error)
        {
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!::GetMonitorInfoW(monitor, &info))
            {
                error = lastWindowsError();
                return {};
            }
            error.clear();
            DisplayInfo display{};
            display.bounds = { info.rcMonitor.left, info.rcMonitor.top, info.rcMonitor.right, info.rcMonitor.bottom };
            display.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
            display.id = info.szDevice;
            display.deviceName = info.szDevice;
            DISPLAY_DEVICEW device{};
            device.cb = sizeof(device);
            for (DWORD i = 0; ::EnumDisplayDevicesW(info.szDevice, i, &device, EDD_GET_DEVICE_INTERFACE_NAME); ++i)
            {
                if ((device.StateFlags & DISPLAY_DEVICE_ACTIVE) && device.DeviceID[0])
                {
                    display.id = device.DeviceID;
                    break;
                }
            }

            // The integer rate remains available when the driver omits the detailed mode.
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (::EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1)
            {
                display.refreshHz = static_cast<double>(mode.dmDisplayFrequency);
            }
            return display;
        }

        BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
        {
            auto& enumeration = *reinterpret_cast<Enumeration*>(data);
            try
            {
                std::error_code error{};
                DisplayInfo display = readDisplay(monitor, error);
                if (!error)
                {
                    enumeration.displays.push_back(std::move(display));
                }
                return TRUE;
            }
            catch (...)
            {
                enumeration.error = std::current_exception();
                return FALSE;
            }
        }

        void readDisplayModes(const std::span<DisplayInfo> displays)
        {
            std::vector<DISPLAYCONFIG_PATH_INFO> paths{};
            std::vector<DISPLAYCONFIG_MODE_INFO> modes{};
            UINT32 pathCount{};
            UINT32 modeCount{};
            LONG status{};
            do
            {
                if (::GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS
                    || !pathCount)
                {
                    return;
                }
                paths.resize(pathCount);
                modes.resize(modeCount);
                status = ::QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(),
                    &modeCount, modes.data(), nullptr);
            } while (status == ERROR_INSUFFICIENT_BUFFER);
            if (status != ERROR_SUCCESS)
            {
                return;
            }

            paths.resize(pathCount);
            for (const DISPLAYCONFIG_PATH_INFO& path : paths)
            {
                DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
                target.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target),
                    path.targetInfo.adapterId, path.targetInfo.id };
                const bool hasTarget = ::DisplayConfigGetDeviceInfo(&target.header) == ERROR_SUCCESS;
                const bool hasPath = hasTarget && target.monitorDevicePath[0];
                auto display = std::ranges::find_if(displays, [&](const DisplayInfo& item) {
                    return hasPath && ::CompareStringOrdinal(item.id.c_str(), -1,
                        target.monitorDevicePath, -1, TRUE) == CSTR_EQUAL;
                });
                if (display == displays.end())
                {
                    DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
                    source.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source),
                        path.sourceInfo.adapterId, path.sourceInfo.id };
                    if (::DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS)
                    {
                        continue;
                    }
                    display = std::ranges::find_if(displays, [&](const DisplayInfo& item) {
                        return (!hasPath || item.id == item.deviceName)
                            && ::CompareStringOrdinal(item.deviceName.c_str(), -1,
                                source.viewGdiDeviceName, -1, TRUE) == CSTR_EQUAL;
                    });
                    if (display == displays.end())
                    {
                        continue;
                    }
                }
                if (hasTarget)
                {
                    display->model = target.monitorFriendlyDeviceName;
                }
                DISPLAYCONFIG_RATIONAL rate = path.targetInfo.refreshRate;
                const UINT32 index = path.targetInfo.modeInfoIdx;
                if ((!rate.Numerator || !rate.Denominator) && index < modeCount
                    && modes[index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET)
                {
                    rate = modes[index].targetMode.targetVideoSignalInfo.vSyncFreq;
                }
                if (rate.Numerator && rate.Denominator)
                {
                    display->refreshHz = static_cast<double>(rate.Numerator) / rate.Denominator;
                }
            }
        }
    }

    Displays connectedDisplays()
    {
        Enumeration enumeration{};
        if (!::EnumDisplayMonitors(nullptr, nullptr, collectMonitor, reinterpret_cast<LPARAM>(&enumeration)))
        {
            const std::error_code error = lastWindowsError();
            if (enumeration.error)
            {
                std::rethrow_exception(enumeration.error);
            }
            throw std::system_error(error, "Could not enumerate displays");
        }
        readDisplayModes(enumeration.displays);
        std::ranges::sort(enumeration.displays, [](const DisplayInfo& left, const DisplayInfo& right) {
            return std::tie(left.bounds.left, left.bounds.top, left.id)
                < std::tie(right.bounds.left, right.bounds.top, right.id);
        });
        return std::move(enumeration.displays);
    }

    DisplayInfo displayInfo(const HMONITOR monitor, std::error_code& error)
    {
        DisplayInfo display = readDisplay(monitor, error);
        if (!error)
        {
            readDisplayModes({ &display, 1 });
        }
        return display;
    }
}

namespace ClaFi
{
    using namespace ClaFi::PlatformImplementation::Windows;

    // DWM attributes newer than the SDK this may build against, stated by number. A system that
    // does not know one refuses it, and the refusal changes nothing.
    constexpr DWORD k_dwmCornerPreference = 33;
    constexpr DWORD k_dwmBorderColor = 34;
    constexpr DWORD k_dwmCornerDoNotRound = 1;
    constexpr DWORD k_dwmColorNone = 0xFFFFFFFE;

    namespace
    {
        // The side button a WM_XBUTTON or WM_NCXBUTTON message names in its wParam.
        [[nodiscard]] SideButton sideButtonOf(const WPARAM wParam)
        {
            return GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? SideButton::Back : SideButton::Forward;
        }
    }

    class FormWindow::DisplayObserver
    {
    public:
        explicit DisplayObserver(FormWindow&);
        ~DisplayObserver();
    public:
        EventDispatcher events;
        HMONITOR monitor{};
        bool configurationChanged{};
    private:
        // Windows sends display broadcasts to top-level windows. A preview is a child.
        class BroadcastWindow final : public MessageWindow
        {
        public:
            explicit BroadcastWindow(FormWindow&);
        public:
            void wndProc(WinApiMsg&) override;
        private:
            FormWindow& m_window;
        };
    private:
        std::optional<BroadcastWindow> m_receiver;
        HDEVNOTIFY m_notification{};
    };

    FormWindow::DisplayObserver::DisplayObserver(FormWindow& window)
    {
        HWND target = window.handle();
        monitor = ::MonitorFromWindow(target, MONITOR_DEFAULTTONEAREST);
        if (::GetWindowLongPtrW(target, GWL_STYLE) & WS_CHILD)
            target = m_receiver.emplace(window).handle();

        DEV_BROADCAST_DEVICEINTERFACE_W filter{};
        filter.dbcc_size = sizeof(filter);
        filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        filter.dbcc_classguid = GUID_DEVINTERFACE_MONITOR;
        m_notification = ::RegisterDeviceNotificationW(target, &filter, DEVICE_NOTIFY_WINDOW_HANDLE);
        if (!m_notification)
            ::OutputDebugStringW(L"Could not register for monitor notifications.\n");
    }

    FormWindow::DisplayObserver::~DisplayObserver()
    {
        if (m_notification)
            ::UnregisterDeviceNotification(m_notification);
    }

    FormWindow::DisplayObserver::BroadcastWindow::BroadcastWindow(FormWindow& window)
        :
        MessageWindow{ reinterpret_cast<HINSTANCE>(
            ::GetWindowLongPtrW(window.handle(), GWLP_HINSTANCE)), nullptr },
        m_window{ window }
    {
    }

    void FormWindow::DisplayObserver::BroadcastWindow::wndProc(WinApiMsg& msg)
    {
        m_window.displayBroadcast(msg);
    }

    FormWindow::FormWindow(WindowsManager& owner, IForm& form, WindowRole role, IForm* parentForm)
        :
        Window{ owner, role,
            parentForm ? static_cast<FormWindow&>(parentForm->wnd_window()).handle() : nullptr },
        m_form{ form }
    {
        if (role == WindowRole::Menu && parentForm)
        {
            m_fileDropPopup = static_cast<FormWindow&>(parentForm->wnd_window()).handlingFileDrop();
        }
        dwmEnableDarkMode();
        m_statedBounds = bounds();
        // **Made before any other window this one owns**, so it stands lowest among them: a tooltip
        // or a menu raised later stands above the shadow rather than under it.
        m_shadow = std::make_unique<ShadowWindow>(
            owner.appHandle(), WindowsManager::shadowClassName(), handle());
    }

    FormWindow::~FormWindow()
    {
        revokeFileDrops();
    }

    double FormWindow::monitorRefreshRate(const HMONITOR monitor)
    {
        std::error_code error{};
        return displayInfo(monitor, error).refreshHz;
    }

    EventConnection FormWindow::onDisplayChange(std::function<void(DisplayChangeEvent&)> handler)
    {
        if (!m_displayObserver)
            m_displayObserver = std::make_unique<DisplayObserver>(*this);
        return m_displayObserver->events.connect<DisplayChangeEvent>(std::move(handler));
    }

    void FormWindow::show()
    {
        if (!m_dwmFrameDisabled)
        {
            m_dwmFrameDisabled = true;
            dwmDisableFrame();
        }
        if (m_frameStale)
        {
            m_frameStale = false;
            reframe();
        }
        if (m_fileDropPopup)
        {
            // Menus receive keyboard input through their owner. Only a drop asks for activation.
            const HWND receiver = ::GetWindow(handle(), GW_OWNER);
            if (receiver && ::GetForegroundWindow() != receiver)
            {
                ::SetForegroundWindow(receiver);
            }
            ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
        }
        Window::show();
        if (m_fileDropPopup)
        {
            // Showing an owned menu can put it behind the drag source. Raise the menu alone.
            ::SetWindowPos(handle(), HWND_TOPMOST, 0, 0, 0, 0,
                SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOMOVE | SWP_NOSIZE);
        }
    }

    void FormWindow::update()
    {
        paint();
    }

    void FormWindow::setFrame(const WindowFrame& value)
    {
        if (frameDesign() == value)
            return;
        const FrameMargins ringBefore = ring();
        const WindowFrame before = appliedFrame();
        Window::setFrame(value);
        if (ring() == ringBefore && appliedFrame() == before)
            return;
        restateFrame(ringBefore);
    }

    void FormWindow::setSizeRange(ScaledSize minSize, ScaledSize maxSize)
    {
        const FrameMargins ringBefore = ring();
        Window::setSizeRange(minSize, maxSize);
        if (ring() != ringBefore)
            restateFrame(ringBefore);
    }

    // **The window keeps its own dirty rect and raises its own paint.** It has no redirection
    // surface, so the update region the system keeps for it and the rect BeginPaint answers with
    // are not about anything the window shows; what the form invalidated is recorded here, in the
    // surface, and painted when the posted paint message arrives or update() asks.
    void FormWindow::invalidateRect(const IntRect* value)
    {
        if (!handle())
            return;
        if (!value)
            m_surfaceWholeDirty = true;
        else
            m_surfaceDirty.unionWith(*value);
        schedulePaint();
    }

    ColorByte FormWindow::alpha()
    {
        return m_alpha;
    }

    void FormWindow::setAlpha(ColorByte value)
    {
        m_alpha = value;
        if (m_presenter)
            m_presenter->setOpacity(value / 255.0f);
        if (m_shadow)
            m_shadow->setAlpha(value);
    }

    void FormWindow::setStoredBounds(const IntRect& value)
    {
        // A maximized or minimized window keeps its size and only records the rect for its
        // restore, so there is nothing to make ready.
        if (!isMaximized() && !isMinimized())
            stateBounds(value);
        const ScopedPushPop<bool> lockDpiChange{ m_lockDpiChange, true };
        setBounds(value);
    }

    // **The edges are the geometry's**: the client area reaches past it by the ring, and a point in
    // the ring is on the shadow, outside the window the user sees. Each edge's zone runs from the
    // ring outside it to a frame's width inside it; a corner reaches further along both edges
    // that meet in it, being the smaller target.
    LRESULT FormWindow::getBorderSizingHitTest(IntPoint mp)
    {
        LRESULT result = HTCLIENT;
        // A dialog its content sizes has no edges to take, and neither has a fullscreen one: they
        // belong to the controls there. A menu says it as well, and the user may size one that
        // states an open range - see Window::userSized.
        if ((userSized() && !isFullscreen()) || WindowRole::Menu == role())
        {
            const int inside = ::GetSystemMetrics(SM_CXFRAME) * 2;
            const int corner = inside * 4;
            const IntRect window = ring().innerRect(WindowBase::clientRect());
            switch (resizeEdgeAt(window, mp, inside, corner))
            {
                case ResizeEdge::None:
                    break;
                case ResizeEdge::Top:
                    result = HTTOP;
                    break;
                case ResizeEdge::TopLeft:
                    result = HTTOPLEFT;
                    break;
                case ResizeEdge::TopRight:
                    result = HTTOPRIGHT;
                    break;
                case ResizeEdge::Bottom:
                    result = HTBOTTOM;
                    break;
                case ResizeEdge::BottomLeft:
                    result = HTBOTTOMLEFT;
                    break;
                case ResizeEdge::BottomRight:
                    result = HTBOTTOMRIGHT;
                    break;
                case ResizeEdge::Left:
                    result = HTLEFT;
                    break;
                case ResizeEdge::Right:
                    result = HTRIGHT;
                    break;
            }
        }
        // A menu is not sized unless it states a range the user may move in: its edges are
        // non-client and nothing more. See Window::userSized
        if (WindowRole::Menu == role() && result != HTCLIENT && !userSized())
            result = HTBORDER;
        return result;
    }

    void FormWindow::wndProc(WinApiMsg& msg)
    {
        Window::wndProc(msg);
        displayBroadcast(msg);
        switch (msg.msg)
        {
        // **The system asking** - Alt+F4, the taskbar, a shutdown. The form closes itself the way
        // its own close button does, so what happens on a close happens on every close.
        case WM_CLOSE:
            m_form.wnd_closeRequested();
            msg.handled = true;
            msg.result = 0;
            break;

        case WM_DESTROY:
            revokeFileDrops();
            // PostQuitMessage is called from WindowsManager.windowDeleted();
            //if (&m_form == appContext().mainForm())
            //    ::PostQuitMessage(0);
            break;

        case WM_SYSCOMMAND:
            // **A fullscreen window is placed by setFullscreen alone.** The system's own menu
            // still offers to move it, and a command that would move or size a shown window is
            // not passed on. A minimized one is still restored.
            if (isFullscreen() && !isMinimized())
            {
                switch (msg.wParam & 0xFFF0)
                {
                case SC_MOVE:
                case SC_SIZE:
                case SC_MAXIMIZE:
                case SC_RESTORE:
                    msg.result = 0;
                    msg.handled = true;
                    return;
                }
            }
            // The low four bits belong to the system, so the command is what is left of wParam
            // above them. A maximize from a double-click on the caption carries something in
            // them; one sent from our own code does not.
            switch (msg.wParam & 0xFFF0)
            {
            case SC_MINIMIZE:
                m_form.wnd_minimize();
                break;
            case SC_RESTORE:
                m_form.wnd_restore();
                break;
            case SC_MAXIMIZE:
                m_form.wnd_maximize();
                break;
            case SC_KEYMENU:
                // Alt or F10 on its own, with lParam carrying the character when one came with
                // it. DefWindowProc answers the bare press by entering the menu loop, which is
                // modal: it takes the messages the window would otherwise get, so the pointer
                // stops moving the hover until the next Alt leaves the loop again. There is no
                // menu bar for it to open - the title bar is the form's own - so the loop has
                // nothing to do but swallow input, and Alt is left free to do what every other
                // key does and show where the focus is. Alt with a character still goes to
                // DefWindowProc, which is what keeps Alt+Space opening the system menu, and
                // Alt+F4 arrives as SC_CLOSE rather than through here at all.
                if (!msg.lParam)
                    msg.handled = true;
                break;
            }
            break;

        // **The user has taken the window's frame.** The message comes as the move or size loop
        // begins, before the first WM_SIZE, so the form is settled on staying where the drag puts
        // it before it is asked to lay out at a size it has not taken yet.
        case WM_ENTERSIZEMOVE:
            m_inSizeMove = true;
            m_form.wnd_userFrameStarted();
            break;

        // The loop is over, and the focus it moved is back where it belongs.
        case WM_EXITSIZEMOVE:
            m_inSizeMove = false;
            m_form.wnd_userFrameEnded();
            break;

        // **The whole window is the client area**: the frame is the framework's own, drawn in the
        // surface. Maximized included: the system sizes a maximized window to the work area plus
        // its resize borders, so the client hangs off the monitor by that much. The form is told
        // by how much - WindowFrame::overhang - and lays its content out on the part the screen
        // shows; a pointer driven into a corner or against an edge meets the control standing
        // there through the form's edge reach. See Context and Control-Foundation.
        case WM_NCCALCSIZE:
            msg.result = 0;
            msg.handled = true;
            return;

        case WM_NCLBUTTONDOWN:
        {
            // The caption and the frame are the system's to act on, and the framework is told
            // rather than asked: it has a popup to take down before the window moves. The
            // position is not passed on - the press landed outside everything the form owns.
            if (isFrameHitTest(msg.wParam) || isSystemHitTest(msg.wParam))
            {
                if (!m_form.wnd_systemMouseDown())
                {
                    // Refused, so the press does nothing at all: the window neither moves nor
                    // sizes while the question standing over it is unanswered.
                    msg.result = 0;
                    msg.handled = true;
                    break;
                }
                // The press is the user taking the frame, before the move or size loop begins.
                m_form.wnd_userFrameStarted();
                break;
            }

            IntPoint mp = msg.mousePos();
            ::ScreenToClient(handle(), reinterpret_cast<POINT*>(&mp));
            // Windows puts no number on a message for a client to name a request by, so every
            // press raised from here carries an empty stamp.
            m_form.wnd_ncMouseDown(toSurface(mp).toFloat(), InputStamp{});
            msg.result = 0;
            msg.handled = true;
            break;
        }

        case WM_NCLBUTTONUP:
        {
            if (!isFrameHitTest(msg.wParam))
            {
                IntPoint mp = msg.mousePos();
                ::ScreenToClient(handle(), reinterpret_cast<POINT*>(&mp));
                m_form.wnd_mouseUp(toSurface(mp).toFloat());
                if (!isSystemHitTest(msg.wParam))
                {
                    msg.result = 0;
                    msg.handled = true;
                }
            }
            break;
        }

        case WM_NCMOUSEMOVE:
        {
            if (!isFrameHitTest(msg.wParam))
            {
                IntPoint pt = msg.mousePos();
                pt -= bounds().topLeft();
                m_form.wnd_mouseMove(toSurface(pt).toFloat());
                // TODO: WM_NCMOUSELEAVE
                if (!isSystemHitTest(msg.wParam))
                {
                    msg.result = 0;
                    msg.handled = true;
                }
            }
            break;
        }

        // **A right click on the caption is the window menu**, and it is raised from here rather
        // than left to DefWindowProc, which measures the caption itself and finds none on a window
        // that is all client area. The press is remembered and kept from DefWindowProc; the release
        // over the caption is handed to the form as a context menu, which raises the window menu
        // when nothing on the title bar claims the point - see FormBase::wnd_contextMenu.
        case WM_NCRBUTTONDOWN:
            if (msg.wParam == HTCAPTION)
            {
                m_captionRightPressed = true;
                msg.result = 0;
                msg.handled = true;
            }
            break;

        case WM_NCRBUTTONUP:
        {
            const bool pressed = m_captionRightPressed;
            m_captionRightPressed = false;
            if (pressed && msg.wParam == HTCAPTION)
            {
                IntPoint mp = msg.mousePos();
                ::ScreenToClient(handle(), reinterpret_cast<POINT*>(&mp));
                PointInForm pt = toSurface(mp).toFloat();
                m_form.wnd_contextMenu(&pt, InputStamp{});
                msg.result = 0;
                msg.handled = true;
            }
            break;
        }

        case WM_RBUTTONDOWN:
        case WM_RBUTTONDBLCLK:
            m_rightCaptured = false;
            if (m_form.wnd_rightButton(toSurface(msg.mousePos()).toFloat(), {}, true))
            {
                m_rightCaptured = true;
                ::SetCapture(handle());
                msg.handled = true;
            }
            break;

        case WM_RBUTTONUP:
            m_captionRightPressed = false;
            if (std::exchange(m_rightCaptured, false))
            {
                if (::GetCapture() == handle())
                {
                    ::ReleaseCapture();
                }
                m_form.wnd_rightButton(toSurface(msg.mousePos()).toFloat(), {}, false);
                msg.handled = true;
            }
            break;

        // **A side button acts as it goes down**, and a second press inside the double-click time
        // arrives as a double click. Each of its messages is answered TRUE, which tells the system
        // the window took it - DefWindowProc would otherwise raise a WM_APPCOMMAND on the release.
        case WM_XBUTTONDOWN:
        case WM_XBUTTONDBLCLK:
            m_form.wnd_sideButton(toSurface(msg.mousePos()).toFloat(), sideButtonOf(msg.wParam),
                InputStamp{});
            msg.result = TRUE;
            msg.handled = true;
            break;

        case WM_XBUTTONUP:
            msg.result = TRUE;
            msg.handled = true;
            break;

        case WM_NCXBUTTONDOWN:
        case WM_NCXBUTTONDBLCLK:
            if (!isFrameHitTest(static_cast<WPARAM>(GET_NCHITTEST_WPARAM(msg.wParam))))
            {
                IntPoint mp = msg.mousePos();
                ::ScreenToClient(handle(), reinterpret_cast<POINT*>(&mp));
                m_form.wnd_sideButton(toSurface(mp).toFloat(), sideButtonOf(msg.wParam),
                    InputStamp{});
                msg.result = TRUE;
                msg.handled = true;
            }
            break;

        case WM_NCXBUTTONUP:
            if (!isFrameHitTest(static_cast<WPARAM>(GET_NCHITTEST_WPARAM(msg.wParam))))
            {
                msg.result = TRUE;
                msg.handled = true;
            }
            break;

        case WM_NCHITTEST:
        {
            IntPoint mp = msg.mousePos();
            ::ScreenToClient(handle(), reinterpret_cast<POINT*>(&mp));

            // Tooltip links are client hits. The rest of the surface passes input through.
            if (role() == WindowRole::Tooltip)
            {
                msg.result = m_form.wnd_hitTest(toSurface(mp).toFloat()) == HitTest::Client
                    ? HTCLIENT : HTTRANSPARENT;
                msg.handled = true;
                break;
            }

            msg.result = getBorderSizingHitTest(mp);
            msg.handled = msg.result != HTCLIENT;
            if (!msg.handled)
            {
                switch (m_form.wnd_hitTest(toSurface(mp).toFloat()))
                {
                case HitTest::Client:
                    msg.result = HTCLIENT;
                    break;
                case HitTest::Title:
                    msg.result = HTCAPTION;
                    break;
                case HitTest::MaxButton:
                    //debugBeep();
                    msg.result = HTMAXBUTTON;
                    break;
                case HitTest::Transparent:
                    msg.result = HTTRANSPARENT;
                    break;
                }
                msg.handled = msg.result != HTCLIENT;
            }
            break;
        }

        case WM_ERASEBKGND:
        {
            msg.result = 1;
            msg.handled = true;
            break;
        }

        case WM_SHOWWINDOW:
        {
            invalidateRect(nullptr);
            break;
        }

        // WM_PAINT **is the system's**, raised by a show or an uncover; it is validated, and
        // whatever the form has invalidated by then is painted.
        case WM_PAINT:
        {
            ::PAINTSTRUCT ps;
            ::BeginPaint(handle(), &ps);
            ::EndPaint(handle(), &ps);
            paint();
            msg.handled = true;
            break;
        }

        case WM_PRINT:
        case WM_PRINTCLIENT:
            {
                // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
                m_form.wnd_beforePaint();
                const IntRect rcPaint = clientRect().toInt();
                //m_form.wnd_paint(rcPaint.toFloat());
                //m_form.wnd_canvas().paintTo(reinterpret_cast<CanvasHandle>(msg.wParam), rcPaint, rcPaint.topLeft());
            }
            msg.handled = true;
            break;

        case WM_MOUSEMOVE:
        {
            m_form.wnd_mouseMove(toSurface(msg.mousePos()).toFloat());
            ::TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof ::TRACKMOUSEEVENT;
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = handle();
            tme.dwHoverTime = 0;
            ::TrackMouseEvent(&tme);
            break;
        }
        case WM_MOUSELEAVE:
            m_form.wnd_mouseLeave();
            break;

        case WM_LBUTTONDOWN:
        {
            bool msgHandled = false;
            // The capture is taken either way: a third press can start a drag like any other, and
            // a form that reads it as a triple click still has to hear the moves that follow.
            if (takeTripleClick(msg.mousePos()))
                m_form.wnd_tripleClick(toSurface(msg.mousePos()).toFloat(), InputStamp{});
            else
                m_form.wnd_mouseDown(toSurface(msg.mousePos()).toFloat(), InputStamp{}, msgHandled);
            if (!msgHandled)
                ::SetCapture(handle());
            break;
        }

        case WM_LBUTTONUP:
            ::ReleaseCapture();
            m_form.wnd_mouseUp(toSurface(msg.mousePos()).toFloat());
            break;

        case WM_LBUTTONDBLCLK:
            m_doubleClickPending = true;
            m_doubleClickTime = ::GetMessageTime();
            m_doubleClickPos = msg.mousePos();
            m_form.wnd_doubleClick(toSurface(msg.mousePos()).toFloat(), InputStamp{});
            break;

        case WM_MBUTTONDOWN:
        case WM_MBUTTONDBLCLK:
        case WM_MBUTTONUP:
            m_form.wnd_middleButton(toSurface(msg.mousePos()).toFloat(), InputStamp{},
                msg.msg != WM_MBUTTONUP);
            msg.handled = true;
            break;

        case WM_CONTEXTMENU:
        {
            IntPoint intPt = msg.mousePos();
            if (bool isMouseInput = intPt.x != -1 && intPt.y != -1)
            {
                // Mouse Input
                PointInForm pt = intPt.toFloat();
                pt.offset(-bounds().topLeft().toFloat());
                pt = toSurface(pt);
                m_form.wnd_contextMenu(&pt, InputStamp{});
            }
            else
            {
                // Keyboard Input
                m_form.wnd_contextMenu(nullptr, InputStamp{});
            }
            msg.handled = true;
            break;
        }

        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        {
            constexpr float k_wheelDelta = 120.0f;

            IntPoint pt = msg.mousePos();
            ::ScreenToClient(handle(), reinterpret_cast<POINT*>(&pt));
            pt = toSurface(pt);
            float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(msg.wParam)) / k_wheelDelta;
            switch (msg.msg)
            {
            case WM_MOUSEWHEEL:
                m_form.wnd_mouseWheel(pt.toFloat(), delta);
                break;
            case WM_MOUSEHWHEEL:
                m_form.wnd_mouseHWheel(pt.toFloat(), delta);
                break;
            }
            break;
        }

        // Alt combinations arrive as WM_SYSKEYDOWN rather than WM_KEYDOWN, so both are routed the
        // same way. msg.handled stays false unless a control consumes the key, and staticWndProc
        // hands anything unhandled to DefWindowProc - which is what keeps Alt+F4 and Alt+Space
        // working. A bare Alt or F10 gets that far too, and is stopped at the WM_SYSCOMMAND it
        // turns into: see SC_KEYMENU above.
        case WM_SYSKEYDOWN:
        case WM_KEYDOWN:
        {
            // Bit 30 of lParam is the previous key state: set means the key was already down,
            // which is the system repeating it rather than the user pressing it again.
            constexpr LPARAM k_previousKeyDown = 1 << 30;
            m_form.wnd_keyDown(
                LOWORD(msg.wParam),                     // key kode
                Platform::keyModifiers(),               // modifiers
                (msg.lParam & k_previousKeyDown) != 0,  // is repeat
                msg.handled,                            // handled
                {}                                      // Input stamp
            );
            m_keyDownHandled = msg.handled;
            if (!(msg.lParam & k_previousKeyDown)
                && (msg.wParam == VK_SHIFT || msg.wParam == VK_CONTROL || msg.wParam == VK_MENU))
            {
                m_form.wnd_dragModifiersChanged();
            }
            break;
        }

        // **The character an Alt combination types belongs to its key.** Handed on, DefWindowProc
        // reads it as a menu's mnemonic, finds no menu and beeps - so the character of a key the
        // form answered goes no further. One nothing answered still does, which keeps Alt+Space.
        case WM_SYSCHAR:
            if (m_keyDownHandled)
                msg.handled = true;
            break;

        case WM_SYSKEYUP:
        case WM_KEYUP:
            m_form.wnd_keyUp();
            if (msg.wParam == VK_SHIFT || msg.wParam == VK_CONTROL || msg.wParam == VK_MENU)
            {
                m_form.wnd_dragModifiersChanged();
            }
            break;

        case WM_CHAR:
            m_form.wnd_char(LOWORD(msg.wParam));
            break;

        // **The surface follows the client area**: less the ring, plus the margins. Minimized has
        // no area and nothing to lay out into. The form marks the whole surface and paints it
        // inside the call - see FormBase::wnd_resize - so nothing is invalidated after it: that
        // would post a second whole paint behind the one just made. A rect a placement stated
        // was laid out and painted for before the move - see stateBounds - and the resize
        // reporting it is one that moved nothing.
        //
        // **A step is composed before the next one begins.** The paint the form posted arrives
        // ahead of the next pointer position and waits there for the compositor to show this step,
        // so every step of a drag begins right after a composition with a whole period ahead of it.
        // Steps begun at any moment land after the compositor has started its frame as often as
        // not and are shown a frame late, which is a resize that stutters - on a window whose
        // step costs less than a period, where the compositor is what sets the pace. A step that
        // changed nothing posted no paint and made no frame, and one nobody can see made none
        // either; neither has anything to wait for.
        case WM_SIZE:
            if (msg.wParam != SIZE_MINIMIZED)
            {
                if (m_fitOnRestore)
                {
                    m_fitOnRestore = false;
                    scheduleDisplayUpdate(DisplayUpdate::Fit);
                }
                const IntSize client{ LOWORD(msg.lParam), HIWORD(msg.lParam) };
                m_form.wnd_resize(surfaceSize(client), appliedFrame());
                if (m_paintScheduled && ::IsWindowVisible(handle()))
                    m_awaitComposition = true;
            }
            syncShadow(nullptr);
            break;

        // **The shadow moves first.** Placed from the position about to be taken, it reaches the
        // compositor in the same frame as the window; placed afterwards it trails by one.
        case WM_WINDOWPOSCHANGING:
        {
            const ::WINDOWPOS& pos = *reinterpret_cast<const ::WINDOWPOS*>(msg.lParam);
            if constexpr (Diagnostic::Options::logWindowSteps())
            {
                const IntSize current = bounds().dimensions();
                const bool resized = !(pos.flags & SWP_NOSIZE)
                    && (pos.cx != current.x || pos.cy != current.y);
                if (resized)
                {
                    logStep(std::format(L"{} rect {}x{} to {}x{}",
                        static_cast<const void*>(handle()), current.x, current.y, pos.cx, pos.cy));
                }
            }
            if (m_shadow && !(pos.flags & SWP_NOMOVE))
            {
                const IntRect current = bounds();
                const IntSize size = pos.flags & SWP_NOSIZE ? current.dimensions() : IntSize{ pos.cx, pos.cy };
                const IntRect next = IntRect::FromDimensions({ pos.x, pos.y }, size);
                syncShadow(&next);
            }
            break;
        }

        case WM_WINDOWPOSCHANGED:
            // What the system made of the rect, which the WM_SIZE that follows is measured against.
            m_statedBounds = bounds();
            syncShadow(nullptr);
            scheduleDisplayUpdate(DisplayUpdate::Position);
            m_form.wnd_posChanged();
            break;

        // **The posted paint is the one that clears the flag.** A paint made directly - update()
        // inside a resize step - leaves the posted one standing, so it is not posted twice.
        case k_paintMessage:
            m_paintScheduled = false;
            paint();
            // The wait is made after the paint, so a frame the paint made is waited for too.
            if (m_awaitComposition)
            {
                m_awaitComposition = false;
                ::DwmFlush();
            }
            msg.handled = true;
            break;

        case k_displayUpdateMessage:
            msg.handled = true;
            applyDisplayUpdate();
            break;

        case WM_DPICHANGED:
        {
            // **The scale first, then the rect.** The ring is scaled, and the resize the new rect
            // sends measures the surface with it; the form's own design follows through
            // wnd_setScalePercent and reframes once more with its new margins.
            msg.handled = true;
            setScaleFactor(static_cast<float>(HIWORD(msg.wParam)) / 96.0f);
            if (!m_lockDpiChange && !isFullscreen() && !isMinimized() && !::IsZoomed(handle()))
            {
                const RECT& suggested = *reinterpret_cast<const RECT*>(msg.lParam);
                ::SetWindowPos(handle(), nullptr, suggested.left, suggested.top,
                    suggested.right - suggested.left, suggested.bottom - suggested.top,
                    SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER);
            }
            const int newPercent = static_cast<int>(std::round(100.0f * scaleFactor()));
            m_form.wnd_setScalePercent(newPercent);
            if (!m_lockDpiChange && !m_inSizeMove)
            {
                scheduleDisplayUpdate(DisplayUpdate::Fit);
            }
            break;
        }
        }
    }

    void FormWindow::focusChanged()
    {
        m_form.wnd_focusChanged();
    }

    void FormWindow::fullscreenChanged(const IntRect& nextBounds)
    {
        if (m_presenter)
        {
            m_presenter->stageNextFrame();
        }
        m_form.wnd_fullscreenChanged();
        invalidateRect(nullptr);
        stateBounds(nextBounds);
        if (m_presenter && !m_presenter->publishStagedFrame())
        {
            invalidateRect(nullptr);
        }
    }

    bool FormWindow::isSystemHitTest(WPARAM value)
    {
        // Areas with HTCLIENT and HTMAXBUTTON hittest are processed by the framework.
        //
        // HTMAXBUTTON we only use to trigger the Windows 11 snap menu,
        // which popups when the mouse is hovered over the button,
        // but the clicks of that button we're handling manually.
        // Everything else, including the window resizing or dragging, is processed by the system
        return !(value == HTCLIENT || value == HTMAXBUTTON);
    }

    bool FormWindow::isFrameHitTest(WPARAM value)
    {
        // if the mouse is on the size box we ignoring the message and let the system handle it.
        return inRange(value, HTLEFT, HTBOTTOMRIGHT);
    }

    void FormWindow::dwmEnableDarkMode()
    {
        switch (role())
        {
        case WindowRole::Dialog:
        case WindowRole::Menu:
        case WindowRole::Tooltip:
            HWND h = handle();
            BOOL trueBool = TRUE;
            ::DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &trueBool, sizeof BOOL);
            break;
        }
    }

    void FormWindow::dwmDisableFrame()
    {
        HWND h = handle();
        DWMNCRENDERINGPOLICY policy = DWMNCRP_DISABLED;
        ::DwmSetWindowAttribute(h, DWMWA_NCRENDERING_POLICY, &policy, sizeof policy);
        ::DwmSetWindowAttribute(h, k_dwmCornerPreference, &k_dwmCornerDoNotRound, sizeof k_dwmCornerDoNotRound);
        ::DwmSetWindowAttribute(h, k_dwmBorderColor, &k_dwmColorNone, sizeof k_dwmColorNone);
    }

    bool FormWindow::takeTripleClick(IntPoint mousePos)
    {
        if (!m_doubleClickPending)
            return false;

        m_doubleClickPending = false;

        // The user's own settings, so a run of clicks is as fast and as steady as the one the
        // system already required of the second press. The drag box is stated as its whole width
        // and is centered on the press it is measured from, so half of it reaches each way.
        const LONG elapsed = ::GetMessageTime() - m_doubleClickTime;
        if (elapsed < 0 || static_cast<DWORD>(elapsed) > ::GetDoubleClickTime())
            return false;

        const int slackX = ::GetSystemMetrics(SM_CXDOUBLECLK) / 2;
        const int slackY = ::GetSystemMetrics(SM_CYDOUBLECLK) / 2;
        return std::abs(mousePos.x - m_doubleClickPos.x) <= slackX
            && std::abs(mousePos.y - m_doubleClickPos.y) <= slackY;
    }

    IntPoint FormWindow::toSurface(IntPoint clientPoint) const
    {
        return clientPoint + surfaceOrigin();
    }

    FloatPoint FormWindow::toSurface(FloatPoint clientPoint) const
    {
        return clientPoint + surfaceOrigin().toFloat();
    }

    IntRect FormWindow::clientArea() const
    {
        return IntRect::FromDimensions(surfaceOrigin(), m_statedBounds.dimensions());
    }

    // **A window not shown only keeps the frame**, and applies it on the show. The first design
    // arrives from the form's own constructor, before the form has its content, and a window is
    // placed before it is shown - the placement reads the ring, and the resize it sends tells the
    // form the frame.
    void FormWindow::restateFrame(const FrameMargins& ringBefore)
    {
        if (!::IsWindowVisible(handle()))
        {
            m_frameStale = true;
            return;
        }

        // A ring that grew or shrank moves the window rect and leaves the geometry where it was.
        const FrameMargins band = ring();
        if (band != ringBefore)
        {
            const IntRect rect = band.outerRect(ringBefore.innerRect(bounds()));
            ::SetWindowPos(handle(), nullptr, rect.left, rect.top, rect.width(), rect.height(),
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        reframe();
    }

    void FormWindow::reframe()
    {
        m_form.wnd_resize(surfaceSize(m_statedBounds.dimensions()), appliedFrame());
        invalidateRect(nullptr);
        syncShadow(nullptr);
    }

    void FormWindow::syncShadow(const IntRect* windowRect)
    {
        if (!m_shadow)
            return;
        HWND wnd = handle();
        const bool shown = !appliedFrame().margins.empty() && ::IsWindowVisible(wnd) && !isMinimized();
        if (!shown)
        {
            m_shadow->show(false);
            return;
        }
        const IntRect rect = windowRect ? *windowRect : bounds();
        const IntPoint origin = surfaceOrigin();
        m_shadow->moveTo(rect.topLeft() - origin);
        // **Shown right above its owner.** Showing puts a window at the top of the owner's group,
        // over a tooltip or a menu standing in the shadow's band; it is put back under them.
        if (m_shadow->show(true))
            ::SetWindowPos(m_shadow->handle(), wnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    // **The frame is the whole surface**, and the window shows the part inside its client area:
    // from the bitmap a CPU backend painted, or from the presenter's frame texture a GPU backend
    // drew into. The shadow window paints the margins for itself, from the form's painter, and
    // paints them again on every paint that reaches them: a paint reaching the margins is a size or
    // a design the shadow has to follow, a theme switch as much as a resize. The window's own area
    // is the hole.
    void FormWindow::present(const Graphics::Bitmap* bitmap, const IntRect& dirty)
    {
        const IntRect area = clientArea();
        const IntPoint origin = surfaceOrigin();

        const IntRect part = IntRect::intersection(dirty, area);
        if (!part.empty())
        {
            const IntPoint destination = part.topLeft() - origin;
            m_presenter->setMeasuringFrames(static_cast<bool>(framePresented));
            const bool shown = bitmap
                ? m_presenter->present(*bitmap, part, destination)
                : m_presenter->presentSurface(part, destination);
            // The device went: the next paint builds another and needs the whole surface.
            if (!shown)
                invalidateRect(nullptr);
            if (framePresented)
                framePresented(shown);
        }

        const bool reachesMargins = !area.containsRect(dirty);
        if constexpr (Diagnostic::Options::logWindowSteps())
        {
            if (reachesMargins)
                logStep(std::format(L"{} content", static_cast<const void*>(handle())));
        }
        const WindowFrame frame = appliedFrame();
        const FrameMargins& margins = frame.margins;
        if (!m_shadow || !reachesMargins || margins.empty())
            return;

        // Cast around the border, which stands just past the geometry.
        const IntSize surface = surfaceSize(area.dimensions());
        const FloatRect geometry = margins.innerRect(IntRect::FromSize(surface)).toFloat();
        const FloatRect bordered = geometry.inflated(static_cast<float>(frame.border));
        const IntPoint position = m_statedBounds.topLeft() - origin;
        m_shadow->fill(m_form.wnd_shadowPainter(), surface, bordered, area, position, m_alpha);
        if constexpr (Diagnostic::Options::logWindowSteps())
            logStep(std::format(L"{} shadow", static_cast<const void*>(handle())));
    }

    // **The dirty rect is taken before the form is called**, so what the form invalidates while it
    // paints - a placement that moved, an animation stepping - is kept for the next paint rather
    // than lost with this one. The presenter goes to the form as the paint's native context: a
    // GPU backend draws on its device, a CPU backend ignores it and hands its bitmap back.
    void FormWindow::paint()
    {
        // **A window nobody can see is not painted**, hidden or minimized. Nothing it paints
        // reaches the screen, and the show asks for the whole surface - see WM_SHOWWINDOW.
        if (!::IsWindowVisible(handle()) || isMinimized())
            return;
        IntRect dirty = m_surfaceDirty;
        if (m_surfaceWholeDirty)
        {
            const IntSize surface = surfaceSize(m_statedBounds.dimensions());
            dirty = IntRect::FromSize(surface);
        }
        m_surfaceDirty = {};
        m_surfaceWholeDirty = false;
        if (dirty.empty())
            return;

        if (!m_presenter)
        {
            m_presenter = std::make_unique<CompositionPresenter>(handle());
            m_presenter->setOpacity(m_alpha / 255.0f);
        }
        m_presenter->resize(m_statedBounds.dimensions());

        m_form.wnd_beforePaint();
        // The form paints what this window shows. The margins past it are the shadow window's.
        IntRect shown = IntRect::intersection(dirty, clientArea());
        Graphics::Bitmap* bitmap = nullptr;
        if (!shown.empty())
            m_form.wnd_paint(m_presenter.get(), shown, bitmap);
        present(bitmap, dirty);
    }

    // **Ready before the window moves.** The form is laid out and painted for the rect, the frame
    // presented and the shadow filled around it, and only then does the caller change the rect -
    // so the three reach the compositor together. A frame composed between the move and the
    // paint shows the window at its new rect with the old answer in it and the old ring around
    // it, for as long as the paint and the fill take. The WM_SIZE the move sends afterwards
    // finds a form already at that size and paints nothing - see FormBase::wnd_resize.
    void FormWindow::stateBounds(const IntRect& value)
    {
        m_statedBounds = value;
        m_form.wnd_resize(surfaceSize(value.dimensions()), appliedFrame());
        // A new answer in a window of the size it has - the resize above returns at once - is
        // painted now rather than after the move.
        paint();
    }

    // **One posted message for any number of invalidations.** Posted rather than left to WM_PAINT:
    // a posted message is taken in its turn among the input, where WM_PAINT waits for an empty
    // queue, and the paint it raises covers whatever accumulated by then.
    void FormWindow::schedulePaint()
    {
        if (m_paintScheduled || !handle())
            return;
        m_paintScheduled = true;
        ::PostMessageW(handle(), k_paintMessage, 0, 0);
    }

    void FormWindow::displayBroadcast(const WinApiMsg& msg)
    {
        if (msg.msg == WM_DISPLAYCHANGE || (msg.msg == WM_SETTINGCHANGE && msg.wParam == SPI_SETWORKAREA))
            scheduleDisplayUpdate(DisplayUpdate::Configuration);
        else if (msg.msg == WM_DEVICECHANGE && m_displayObserver)
            scheduleDisplayUpdate(DisplayUpdate::Devices);
    }

    // Let Windows finish moving windows and updating monitor work areas before measuring them.
    void FormWindow::scheduleDisplayUpdate(const DisplayUpdate update)
    {
        if (!handle())
            return;
        const bool fit = update == DisplayUpdate::Fit || update == DisplayUpdate::Configuration;
        if (fit && role() == WindowRole::Dialog && ::IsWindowVisible(handle()))
            m_displayFitPending = true;
        if (m_displayObserver && (update == DisplayUpdate::Configuration || update == DisplayUpdate::Devices))
            m_displayObserver->configurationChanged = true;

        if (m_displayUpdatePosted)
            return;
        if (!m_displayFitPending)
        {
            if (!m_displayObserver)
                return;
            if (!m_displayObserver->configurationChanged
                && m_displayObserver->monitor == ::MonitorFromWindow(handle(), MONITOR_DEFAULTTONEAREST))
                return;
        }
        m_displayUpdatePosted = ::PostMessageW(handle(), k_displayUpdateMessage, 0, 0) != FALSE;
    }

    void FormWindow::applyDisplayUpdate()
    {
        if (std::exchange(m_displayFitPending, false))
            fitToDisplay();
        m_displayUpdatePosted = false;
        if (!m_displayObserver)
            return;

        DisplayObserver& observer = *m_displayObserver;
        const HMONITOR monitor = ::MonitorFromWindow(handle(), MONITOR_DEFAULTTONEAREST);
        DisplayChangeEvent event;
        event.monitorChanged = std::exchange(observer.monitor, monitor) != monitor;
        event.configurationChanged = std::exchange(observer.configurationChanged, false);
        if (!event.monitorChanged && !event.configurationChanged)
            return;
        try
        {
            observer.events.emit(event);
        }
        catch (const std::exception& error)
        {
            ::OutputDebugStringA(error.what());
            ::OutputDebugStringA("\n");
        }
    }

    void FormWindow::fitToDisplay()
    {
        if (!::IsWindowVisible(handle()))
        {
            return;
        }
        // The normal window needs its own check when Windows restores it.
        const bool minimized = isMinimized();
        m_fitOnRestore = minimized || ::IsZoomed(handle());
        if (minimized)
        {
            return;
        }
        const IntRect current = bounds();
        const IntRect target = boundsForDisplay(current);
        if (target == current)
        {
            return;
        }
        stateBounds(target);
        ::SetWindowPos(handle(), nullptr, target.left, target.top, target.width(), target.height(),
            SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }

}
