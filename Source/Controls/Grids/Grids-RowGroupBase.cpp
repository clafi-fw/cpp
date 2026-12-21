module ClaFi.Controls.Grids;

import :Descriptor;
import :RowBase;
import :SubGrid;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls::Grids
{
    RowGroupBase::~RowGroupBase()
    {
        releaseChildren();
    }

    SubGrid& RowGroupBase::body()
    {
        return static_cast<SubGrid&>(*m_controls[k_body]);
    }

    bool RowGroupBase::setBodyExpanded(const bool expanded)
    {
        const bool selected = !expanded && body().containsNested(m_descriptor.selectedRow());
        body().setVisible(expanded);
        return selected;
    }

    ChildSearchPolicy RowGroupBase::childSearchPolicy(const Control& child) const
    {
        if (&child == m_controls[k_body].get())
            return ChildSearchPolicy::RevealOnMatch;
        return RowBase::childSearchPolicy(child);
    }

    void RowGroupBase::preCalcColumn(const FormContext& formContext, Column& column)
    {
        for (RowBase& row : body().controlsAs<RowBase>())
            row.preCalcColumn(formContext, column);
    }

    void RowGroupBase::calculateCellControls(FormBase& form)
    {
        for (RowBase& row : body().controlsAs<RowBase>())
            row.calculateCellControls(form);
    }

    GridBase* RowGroupBase::subGrid()
    {
        return &body();
    }

    ScaledSize RowGroupBase::calculateContent(AlignEvent& event)
    {
        return Control::calculateColumns(event, controls(), false);
    }

    void RowGroupBase::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& contentDimensions)
    {
        ScaledSize calculatedContent = scaledSize() - event.scaledPadding() * 2;
        calculatedContent.x = contentDimensions.x;// std::max(calculatedContent.x, contentDimensions.x);
        contentDimensions = { 0, 0 };
        return Control::alignSingleColumn(event, controls().begin(), controls().end(),
            position, calculatedContent, contentDimensions);
    }

    void RowGroupBase::createSubGrid(GridDescriptor& descriptor)
    {
        CreateParams childParams{ *this };
        m_controls[k_body] = std::make_unique<SubGrid>(childParams, descriptor);
    }
}
