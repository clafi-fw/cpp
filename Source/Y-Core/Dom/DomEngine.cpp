module ClaFi.Core.DomEngine;

import :Core;
import :Section;
import :Sequence;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Dom
{
    void Section::setChild(const std::wstring_view key, std::unique_ptr<DomNodeBase> node)
    {
        if (node)
            node->setParent(this);
        m_children[std::wstring{ key }] = std::move(node);
    }

    SequenceBase::SequenceBase(SequenceBase&& other) noexcept
        :
        DomNodeBase{ std::move(other) },
        m_children{ std::move(other.m_children) }
    {
        attachChildren();
    }

    SequenceBase& SequenceBase::operator=(SequenceBase&& other) noexcept
    {
        if (this != &other)
        {
            DomNodeBase::operator=(std::move(other));
            m_children = std::move(other.m_children);
            attachChildren();
        }
        return *this;
    }

    void SequenceBase::attachChildren()
    {
        for (const auto& child : m_children)
        {
            if (child)
                child->setParent(this);
        }
    }

    void storeSequenceChild(SequenceBase& owner, const std::size_t index,
        std::unique_ptr<DomNodeBase> node)
    {
        if (!node || index > owner.size())
            noReach("Dom: Invalid sequence child or index.");
        node->setParent(&owner);
        if (index == owner.size())
            owner.children().push_back(std::move(node));
        else
            owner.children()[index] = std::move(node);
    }
}
