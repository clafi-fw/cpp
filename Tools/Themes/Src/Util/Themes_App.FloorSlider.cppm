export module Themes_App.FloorSlider;

import Themes_App.RuleSlider;
import ClaFi.Controls.Slider;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // A dark mode floor slider whose slot shows a surface at elevation 0 lifted to each floor.
    export class FloorSlider : public SampledSlider
    {
    public:
        template <typename... Args>
        explicit FloorSlider(const CreateParams&, Args&&...);
        // Where the ramp takes its hue and saturation from, bound before the first paint.
        void setBase(Hsl);
    protected:
        float stepSize() override { return k_step; }
        void paintSlot(PaintEvent&, const FloatRect&, SlotSpan) override;
        Color thumbColor(PaintEvent&, FloatPoint&) override;
        void writeValueTooltip(Text&, EventPhase) const override;
    private:
        // The base at elevation 0 in dark mode, on the floor a relative position stands for.
        [[nodiscard]] Color sampleAt(float position, const Hsl& base) const;
    private:
        static constexpr float k_step{ 0.01f }; // an arrow press, as the tooltip reads
        Hsl m_base{};
    };


    //----------------------------------------------------------------------------


    template <typename... Args>
    FloorSlider::FloorSlider(const CreateParams& params, Args&&... args)
        :
        SampledSlider{ params, std::forward<Args>(args)... }
    {
    }
}
