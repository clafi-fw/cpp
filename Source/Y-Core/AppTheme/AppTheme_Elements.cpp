module ClaFi.Core.AppTheme_Elements;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    ElementTable::ElementTable(const FrameworkElements framework,
        const ElementDeclarationList& declarations)
    {
        for (const UiElementDescriptor& descriptor : framework)
        {
            declare(L"ClaFi", ElementId{ descriptor.token }, false);
        }
        for (const ElementDeclarations& group : declarations)
        {
            if (group.owner.empty())
            {
                noReach("Element declarations need an owner.");
            }
            for (const ElementId id : group.provided)
            {
                declare(group.owner, id, false);
            }
            for (const ElementId id : group.local)
            {
                declare(group.owner, id, true);
            }
        }
        for (const ElementDeclarations& group : declarations)
        {
            for (const ElementId id : group.provided)
            {
                requireStyle(group.owner, id);
            }
            for (const ElementId id : group.required)
            {
                requireStyle(group.owner, id);
            }
        }
    }

    UiElement ElementTable::indexOf(const ElementId id) const
    {
        const auto entry = m_byToken.find(id.token);
        if (entry == m_byToken.end())
        {
            noReach(toUtf8(std::format(L"Unknown element '{}'.", id.token)));
        }
        return entry->second.index;
    }

    void ElementTable::declare(const std::wstring_view owner, const ElementId id, const bool local)
    {
        if (id.token.empty())
        {
            noReach(toUtf8(std::format(L"{} declared an empty element token.", owner)));
        }
        const auto [entry, inserted] = m_byToken.try_emplace(std::wstring{ id.token },
            std::wstring{ owner }, static_cast<UiElement>(m_styleNames.size()));
        if (!inserted)
        {
            noReach(toUtf8(std::format(L"Element '{}' is declared by both {} and {}.",
                id.token, entry->second.owner, owner)));
        }
        const std::wstring_view token = entry->first;
        m_styleNames.push_back(local ? std::wstring_view{} : token);
    }

    void ElementTable::requireStyle(const std::wstring_view owner, const ElementId id)
    {
        const auto entry = m_byToken.find(id.token);
        if (entry == m_byToken.end())
        {
            noReach(toUtf8(std::format(L"{} requires undeclared element '{}'.", owner, id.token)));
        }
        const std::wstring_view name = m_styleNames[static_cast<std::size_t>(entry->second.index)];
        if (!name.empty()
            && std::ranges::find(m_themeRequirements, name) == m_themeRequirements.end())
        {
            m_themeRequirements.push_back(name);
        }
    }
}
