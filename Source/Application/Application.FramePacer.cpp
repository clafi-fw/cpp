module ClaFi.App.FramePacer;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.System.Events;
import ClaFi.StdLib;

namespace ClaFi
{
    FramePacer::FramePacer(FormBase& form, std::function<void()> requestFrame)
        :
        m_form{ form },
        m_requestFrame{ std::move(requestFrame) },
        m_painted{ m_form.appContext().events().connect<FormPaintedEvent>([this](FormPaintedEvent& event) {
            if (active() && m_period == Clock::duration::zero() && &event.sender() == &m_form)
            {
                m_timer->requestIdleFrame();
            }
        }) }
    {
        if (auto* limit = m_form.appContext().frameLimit())
        {
            m_limitChanged = ScopedEventConnection{ limit->connectEvent([this](Dom::ChangeEvent&) {
                if (active())
                {
                    applyLimit();
                }
            }) };
        }
    }

    void FramePacer::start()
    {
        if (!active())
        {
            applyLimit();
        }
    }

    void FramePacer::stop()
    {
        m_timer.reset();
    }

    void FramePacer::applyLimit()
    {
        const auto* setting = m_form.appContext().frameLimit();
        const int fps = setting ? supportedLimit(setting->get()) : 0;
        m_timer = createTimer();
        m_period = fps ? std::chrono::ceil<Clock::duration>(std::chrono::duration<double>{ 1.0 / fps })
            : Clock::duration::zero();
        m_deadline = Clock::now();
        try
        {
            if (fps)
            {
                m_timer->scheduleAt(m_deadline);
            }
            else
            {
                m_timer->requestIdleFrame();
            }
        }
        catch (...)
        {
            stop();
            throw;
        }
    }

    void FramePacer::frameDue()
    {
        if (m_period != Clock::duration::zero())
        {
            const auto now = Clock::now();
            m_deadline += m_period;
            if (m_deadline <= now)
            {
                // Skip missed frames while keeping the cadence of the original deadline.
                m_deadline += ((now - m_deadline) / m_period + 1) * m_period;
            }
            m_timer->scheduleAt(m_deadline);
        }
        m_requestFrame();
    }
}
