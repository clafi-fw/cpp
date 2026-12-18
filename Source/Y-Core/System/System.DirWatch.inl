// The platform implementation unit includes these definitions after DirWatch::Impl.
namespace ClaFi
{
    DirWatch::DirWatch(const std::filesystem::path& path)
        :
        m_path{ path }
    {
        m_coalesceTimer.onTick([this](TimerEvent&) {
            notifyListeners();
        });
        m_impl = std::make_unique<Impl>(*this);
    }

    DirWatch::~DirWatch() = default;

    void DirWatch::restart()
    {
        m_impl->start();
    }

    bool DirWatch::watching() const
    {
        return m_impl->watching();
    }
}
