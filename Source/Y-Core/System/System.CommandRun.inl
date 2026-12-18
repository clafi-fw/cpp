// The platform implementation unit includes these definitions after CommandRun::Impl.
namespace ClaFi
{
    CommandRun::CommandRun(const std::wstring_view commandLine)
    {
        m_doneTimer.onTick([this](TimerEvent&) {
            deliver();
        });
        m_impl = std::make_unique<Impl>(*this, commandLine);
    }

    CommandRun::~CommandRun() = default;
}
