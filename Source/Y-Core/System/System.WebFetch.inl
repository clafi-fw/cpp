// The platform implementation unit includes these definitions after WebFetch::Impl.
namespace ClaFi
{
    WebFetch::WebFetch(const std::wstring_view url)
        :
        m_url{ url }
    {
        m_doneTimer.onTick([this](TimerEvent&) {
            deliver();
        });
        m_impl = std::make_unique<Impl>(*this);
    }

    WebFetch::~WebFetch() = default;

    WebFetch::Impl::Impl(WebFetch& owner)
        :
        m_owner{ owner }
    {
        m_thread = owner.startWorker(m_cancelled, [this](std::string& body, std::wstring& failure) {
            return fetch(body, failure);
        });
    }

    WebFetch::Impl::~Impl()
    {
        m_cancelled = true;
        interrupt();
        if (m_thread.joinable())
            m_thread.join();
    }
}
