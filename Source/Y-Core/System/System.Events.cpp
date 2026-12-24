module;
#include "Switches.h"

module ClaFi.Core.System.Events;

import ClaFi.StdLib;

#if CLAFI_COMPACT_EVENTS
namespace ClaFi
{
    EventDispatcher::StoredCallback::StoredCallback(const StoredCallback& other)
        :
        m_invoke{ other.m_invoke },
        m_operations{ other.m_operations }
    {
        if (m_operations)
            m_operations->copy(m_data, other.m_data);
        else
            std::memcpy(m_data, other.m_data, k_inlineBytes);
    }

    EventDispatcher::StoredCallback::StoredCallback(StoredCallback&& other) noexcept
        :
        m_invoke{ other.m_invoke },
        m_operations{ other.m_operations }
    {
        if (m_operations)
            m_operations->move(m_data, other.m_data);
        else
            std::memcpy(m_data, other.m_data, k_inlineBytes);
    }

    EventDispatcher::StoredCallback::~StoredCallback()
    {
        if (m_operations)
            m_operations->destroy(m_data);
    }

    EventDispatcher::StoredCallback& EventDispatcher::StoredCallback::operator=(const StoredCallback& other)
    {
        if (this != &other)
            *this = StoredCallback{ other };
        return *this;
    }

    EventDispatcher::StoredCallback& EventDispatcher::StoredCallback::operator=(StoredCallback&& other) noexcept
    {
        if (this != &other)
        {
            std::destroy_at(this);
            std::construct_at(this, std::move(other));
        }
        return *this;
    }
}
#endif
