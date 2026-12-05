module;
#include "Windows.Headers.h"
#include <commctrl.h>
#pragma comment(lib, "Comctl32.lib")

module ClaFi.App.FramePacer;

import ClaFi.Platform.Windows.FormWindow;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.FormContext;
import ClaFi.StdLib;

namespace ClaFi
{
    class FramePacer::PlatformTimer final : public Timer
    {
    public:
        explicit PlatformTimer(FramePacer&);
        ~PlatformTimer() override;
    public:
        void scheduleAt(Clock::time_point deadline) override;
        void requestIdleFrame() override;
    private:
        static void CALLBACK timerReady(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT);
        static LRESULT CALLBACK windowMessage(HWND, UINT, WPARAM, LPARAM, UINT_PTR id, DWORD_PTR data);
        void detach();
    private:
        static constexpr UINT k_frameReady{ WM_APP + 0x120 };
        // A notification already in the queue must not reach a replacement timer at the same address.
        inline static thread_local UINT_PTR s_nextId{};
        const UINT_PTR m_id{ ++s_nextId };
        FramePacer& m_owner;
        HWND m_window;
        HANDLE m_handle{};
        PTP_WAIT m_wait{};
        bool m_idlePending{};
    };

    FramePacer::PlatformTimer::PlatformTimer(FramePacer& owner)
        :
        m_owner{ owner },
        m_window{ static_cast<PlatformImplementation::Windows::FormWindow&>(owner.m_form.window()).handle() }
    {
        if (!::SetWindowSubclass(m_window, windowMessage, m_id, reinterpret_cast<DWORD_PTR>(this)))
        {
            throw std::system_error(::GetLastError(), std::system_category(), "Could not attach the frame timer");
        }
    }

    FramePacer::PlatformTimer::~PlatformTimer()
    {
        detach();
    }

    void FramePacer::PlatformTimer::scheduleAt(const Clock::time_point deadline)
    {
        if (!m_handle)
        {
            m_handle = ::CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                TIMER_MODIFY_STATE | SYNCHRONIZE);
            if (!m_handle && ::GetLastError() == ERROR_INVALID_PARAMETER)
            {
                m_handle = ::CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_MODIFY_STATE | SYNCHRONIZE);
            }
            if (!m_handle)
            {
                throw std::system_error(::GetLastError(), std::system_category(), "Could not create the frame timer");
            }
        }
        if (!m_wait)
        {
            m_wait = ::CreateThreadpoolWait(timerReady, this, nullptr);
            if (!m_wait)
            {
                throw std::system_error(::GetLastError(), std::system_category(), "Could not wait for a frame");
            }
        }
        using TimerTicks = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;
        LARGE_INTEGER due{};
        due.QuadPart = -std::max(1LL, std::chrono::ceil<TimerTicks>(deadline - Clock::now()).count());
        if (!::SetWaitableTimer(m_handle, &due, 0, nullptr, nullptr, FALSE))
        {
            throw std::system_error(::GetLastError(), std::system_category(), "Could not schedule a frame");
        }
        ::SetThreadpoolWait(m_wait, m_handle, nullptr);
    }

    void FramePacer::PlatformTimer::requestIdleFrame()
    {
        if (m_window && !m_idlePending)
        {
            // An internal WM_PAINT yields to queued input before the next Unlimited frame.
            m_idlePending = ::RedrawWindow(m_window, nullptr, nullptr, RDW_INTERNALPAINT) != FALSE;
        }
    }

    void CALLBACK FramePacer::PlatformTimer::timerReady(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT)
    {
        const auto& timer = *static_cast<PlatformTimer*>(context);
        ::PostMessageW(timer.m_window, k_frameReady, timer.m_id, 0);
    }

    LRESULT CALLBACK FramePacer::PlatformTimer::windowMessage(HWND window, UINT message, WPARAM wParam,
        LPARAM lParam, UINT_PTR id, DWORD_PTR data)
    {
        auto& timer = *reinterpret_cast<PlatformTimer*>(data);
        if (message == k_frameReady && wParam == id)
        {
            timer.m_owner.frameDue();
            return 0;
        }
        if (message == WM_PAINT && std::exchange(timer.m_idlePending, false))
        {
            timer.m_owner.frameDue();
        }
        else if (message == WM_NCDESTROY)
        {
            timer.detach();
        }
        return ::DefSubclassProc(window, message, wParam, lParam);
    }

    void FramePacer::PlatformTimer::detach()
    {
        if (m_wait)
        {
            ::SetThreadpoolWait(m_wait, nullptr, nullptr);
            ::WaitForThreadpoolWaitCallbacks(m_wait, TRUE);
            ::CloseThreadpoolWait(std::exchange(m_wait, nullptr));
        }
        if (m_handle)
        {
            ::CloseHandle(std::exchange(m_handle, nullptr));
        }
        if (m_window)
        {
            ::RemoveWindowSubclass(std::exchange(m_window, nullptr), windowMessage, m_id);
        }
    }

    std::unique_ptr<FramePacer::Timer> FramePacer::createTimer()
    {
        return std::make_unique<PlatformTimer>(*this);
    }
}
