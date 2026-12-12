module ClaFi.Core.AppTheme_Elements;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    ElementTable::ElementTable(const ElementDeclarationList& declarations)
    {
        for (const ElementDeclarations& group : declarations)
        {
            if (group.owner.empty())
            {
                noReach("Element declarations need an owner.");
            }
            for (const ElementDescriptor& descriptor : group.provided)
            {
                declare(group.owner, descriptor.id, false, descriptor.metricsRule);
            }
            for (const ElementId id : group.local)
            {
                declare(group.owner, id, true);
            }
        }
        for (const ElementDeclarations& group : declarations)
        {
            for (const ElementDescriptor& descriptor : group.provided)
            {
                requireStyle(group.owner, descriptor.id);
            }
            for (const ElementId id : group.required)
            {
                requireStyle(group.owner, id);
            }
        }
    }

    const ElementRegistration& ElementTable::registrationOf(const ElementId id) const
    {
        const auto entry = m_byToken.find(id.token);
        if (entry == m_byToken.end())
        {
            noReach(toUtf8(std::format(L"Unknown element '{}'.", id.token)));
        }
        return entry->second;
    }

    OptionalElementIndex ElementTable::findStyle(const std::wstring_view name) const
    {
        const auto entry = m_byToken.find(name);
        if (entry == m_byToken.end() || styleName(entry->second.index).empty())
        {
            return {};
        }
        return entry->second.index;
    }

    std::wstring_view ElementTable::styleName(const ElementIndex element) const
    {
        return m_styleNames.at(element.value);
    }

    ElementMetricsRule ElementTable::metricsRule(const ElementIndex element) const
    {
        return m_metricsRules.at(element.value);
    }

    void ElementTable::declare(const std::wstring_view owner, const ElementId id, const bool local,
        const ElementMetricsRule metricsRule)
    {
        if (id.token.empty())
        {
            noReach(toUtf8(std::format(L"{} declared an empty element token.", owner)));
        }
        const auto [entry, inserted] = m_byToken.try_emplace(std::wstring{ id.token },
            std::wstring{ owner }, ElementIndex{ m_styleNames.size() });
        if (!inserted)
        {
            noReach(toUtf8(std::format(L"Element '{}' is declared by both {} and {}.",
                id.token, entry->second.owner, owner)));
        }
        const std::wstring_view token = entry->first;
        m_styleNames.push_back(local ? std::wstring_view{} : token);
        m_metricsRules.push_back(metricsRule);
    }

    void ElementTable::requireStyle(const std::wstring_view owner, const ElementId id)
    {
        const auto entry = m_byToken.find(id.token);
        if (entry == m_byToken.end())
        {
            noReach(toUtf8(std::format(L"{} requires undeclared element '{}'.", owner, id.token)));
        }
        ElementRegistration& registration = entry->second;
        const std::wstring_view name = styleName(registration.index);
        if (name.empty())
        {
            return;
        }
        if (registration.requiredBy.empty())
        {
            m_themeRequirements.push_back(name);
        }
        if (std::ranges::find(registration.requiredBy, owner) == registration.requiredBy.end())
        {
            registration.requiredBy.emplace_back(owner);
        }
    }

    ControlIndices::ControlIndices(const ElementTable& elements)
        :
        button{ elements.indexOf(Elements::Button) },
        toolButton{ elements.indexOf(Elements::ToolButton) },
        tab{ elements.indexOf(Elements::Tab) },
        divider{ elements.indexOf(Elements::Divider) },
        selectionIndicator{ elements.indexOf(Elements::SelectionIndicator) },
        hoverIndicator{ elements.indexOf(Elements::HoverIndicator) },
        scrollButton{ elements.indexOf(Elements::ScrollButton) },
        scrollThumb{ elements.indexOf(Elements::ScrollThumb) },
        selectedText{ elements.indexOf(Elements::SelectedText) },
        foundText{ elements.indexOf(Elements::FoundText) },
        dialog{ elements.indexOf(Elements::Dialog) },
        listItem{ elements.indexOf(Elements::ListItem) },
        menu{ elements.indexOf(Elements::Menu) },
        tooltip{ elements.indexOf(Elements::Tooltip) },
        expander{ elements.indexOf(Elements::Expander) },
        sectionHeader{ elements.indexOf(Elements::SectionHeader) }
    {
    }
}
