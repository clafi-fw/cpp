module ClaFi.Controls.Base.Container;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    void ContainerBase::moveControl(Control& control, const std::size_t destinationIndex)
    {
        const std::optional<std::size_t> sourceIndex = indexOfFirst([&control](const Control& child) {
            return &child == &control;
        });
        if (sourceIndex)
            moveControl(*sourceIndex, destinationIndex);
    }

    void ContainerBase::moveControl(const std::size_t sourceIndex, const std::size_t destinationIndex)
    {
        if (sourceIndex >= m_controls.size())
            return;

        const std::size_t targetIndex = std::min(destinationIndex, m_controls.size() - 1);
        if (moveToPosition(m_controls.begin() + sourceIndex, m_controls.begin() + targetIndex))
            invalidateFormAlign();
    }

    bool ContainerBase::hasShownChild() const
    {
        return std::ranges::any_of(controls(), &Control::shown);
    }
}
