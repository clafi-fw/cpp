module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Expander;

export import ClaFi.Controls.Base.ExpanderBase;

import ClaFi.Controls.Panel;
import ClaFi.Controls.Button;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.WithHeldHeader;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    using ExpanderBaseClass = WithHeldHeader<PanelBase, ExpanderHeader>;

    // A panel whose body is shown or hidden by its header.
    export class Expander : public ExpanderBaseClass
    {
    public:
        using PanelBase::createBody;
        using PanelBase::createBottomBar;
        using PanelBase::topBar;
        using PanelBase::body;
        using PanelBase::bottomBar;
    public:
        template<typename... Args>
        explicit Expander(const CreateParams& params, Args&&...);
        void setHeaderText(const Text& value);
        // The header carries the chevron button and the expanded state, and is what a host
        // reaches for to say anything about either.
        [[nodiscard]] ExpanderHeader& header() { return m_header; }
        [[nodiscard]] const ExpanderHeader& header() const { return m_header; }
    protected:
        // Builds the header as the type named, for a look whose header measures in its own way.
        template<std::derived_from<ExpanderHeader> Header, typename... Args>
        Expander(const CreateParams& params, std::type_identity<Header>, Args&&...);
        [[nodiscard]] const Control* headedBody() const override { return body(); }
        // The body is read shut or open, and opened to show a match in it.
        [[nodiscard]] ChildSearch childSearch(const Control&) const override;
        void revealChild(Control&) override;
    private:
        void bodyToggled(ToggleExpandedEvent&);
    private:
        ExpanderHeader& m_header;
    };

    export template <IsControl BodyType>
        // An expander whose body is a control of the named type.
        class ExpanderWith : public WithBody<Expander, BodyType>
    {
    public:
        using WithBody<Expander, BodyType>::WithBody;
    };


    //-------------------------------------------------------------------------


    // Expander

    template<typename... Args>
    Expander::Expander(const CreateParams& params, Args&&... args)
        :
        Expander{ params, std::type_identity<ExpanderHeader>{}, std::forward<Args>(args)... }
    {
    }

    void Expander::setHeaderText(const Text& value)
    {
        m_header.setHeaderText(value);
    }

    template<std::derived_from<ExpanderHeader> Header, typename... Args>
    Expander::Expander(const CreateParams& params, std::type_identity<Header>, Args&&... args)
        :
        ExpanderBaseClass{
            params,
            expanderStyle(params.indices().expander,
                // What the expander draws of itself, which is what picks its style.
                READ_PROPERTY(ExpanderViewMode, ExpanderViewMode::Section)),
            std::forward<Args>(args)...
        },
        // Only the look is handed on. The header is a control of its own, so a props bag meant
        // for the expander would set its text and its metrics a second time.
        m_header{ createTopBar<Header>(
            VerticalTextAnchor::Center,
            // The same, handed on to the header the expander builds.
            READ_PROPERTY(ExpanderViewMode, ExpanderViewMode::Section)) }
    {
        // The header owns whether the section is open; the body is the host's to show. One
        // answer to the toggle keeps the two in step however the header was worked - the
        // button, a key, a double click on the header, or setExpanded from code.
        m_header.connectEvent<ToggleExpandedEvent>([this](ToggleExpandedEvent& event) {
            bodyToggled(event);
        });
        // A tree row keeps the tool button's radius it was given. The other looks turn the
        // expander's corner, less the padding that stands between the header and its edge.
        if (m_header.viewMode() != ExpanderViewMode::TreeNode)
            m_header.setRadius(params.styleMetrics(params.indices().expander).radius - padding().x);
        holdHeader(m_header);
        Props::ifThereIs<HeaderText>([&](const auto& headerText) {
            setHeaderText(headerText);
            }, std::forward<Args>(args)...);
    }

    ChildSearch Expander::childSearch(const Control& child) const
    {
        if (isChildBody(child))
            return ChildSearch::Revealed;
        return ExpanderBaseClass::childSearch(child);
    }

    void Expander::revealChild(Control&)
    {
        m_header.setExpanded(true);
    }

    // A section shut over the container's current item leaves its header standing for it.
    void Expander::bodyToggled(ToggleExpandedEvent& event)
    {
        body()->setVisible(event.expanded());
        if (event.expanded())
            return;
        if (body()->containsNested(containerCurrentItem(CheckSelf::No)))
            m_header.makeCurrentItem();
    }

}
