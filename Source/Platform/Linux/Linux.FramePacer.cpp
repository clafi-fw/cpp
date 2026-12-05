module ClaFi.App.FramePacer;

import ClaFi.Platform.Linux.Timer;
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
        PlatformImplementation::Linux::TimerManager& m_manager;
        FramePacer& m_owner;
        bool m_pending{};
    };

    FramePacer::PlatformTimer::PlatformTimer(FramePacer& owner)
        :
        m_manager{ *PlatformImplementation::Linux::TimerManager::standing() },
        m_owner{ owner }
    {
    }

    FramePacer::PlatformTimer::~PlatformTimer()
    {
        m_manager.cancel(this);
    }

    void FramePacer::PlatformTimer::scheduleAt(const Clock::time_point deadline)
    {
        m_manager.scheduleAt(this, deadline, [this]() {
            m_pending = false;
            m_owner.frameDue();
        });
        m_pending = true;
    }

    void FramePacer::PlatformTimer::requestIdleFrame()
    {
        if (!m_pending)
        {
            scheduleAt(Clock::now());
        }
    }

    std::unique_ptr<FramePacer::Timer> FramePacer::createTimer()
    {
        return std::make_unique<PlatformTimer>(*this);
    }
}
