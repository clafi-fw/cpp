module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.ColorSlider;

import ClaFi.Controls.Slider;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Core.System.Events;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // One of an Hsl's floats, numbered in the order the Hsl declares them.
    export enum class HslChannel
    {
        Hue,
        Saturation,
        Lightness
    };

    // The color a slider moves one channel of, owned by the caller.
    export struct EditedColor
    {
        Hsl& value;
    };

    // A slider that moves one channel of a color and paints its range.
    export class ColorSlider : public Slider
    {
    public:
        template<typename... Args>
        explicit ColorSlider(const CreateParams&, Args&&...);
    public:
        // The current value of the HSL channel this slider edits. See Controls#colorslider
        [[nodiscard]] float channelValue() const { return *m_channelValue; }
        void invalidateSlot();
        // Reads the channel into the thumb and notch. See Controls#colorslider
        void syncFromChannel(bool notify = false);
        void writeValue(Text& text, EventPhase phase) const;
        void setChannel(HslChannel value);
        void setEditedColor(Hsl& value);
        // A slider over a bare hue rather than over a color. What it edits is one number, so the
        // saturation and lightness its ramp and its thumb are drawn at are the palette's display
        // pair - the same pair a palette swatch carries, so a ramp and a swatch beside it agree.
        void setEditedHue(float& value);
    protected:
        void paintSlot(PaintEvent& event, const FloatRect& slotRect, SlotSpan span) override;
        Color thumbColor(PaintEvent&, FloatPoint&) override;
        void writeValueTooltip(Text& text, EventPhase phase) const override;
        void changed(SliderChangeEvent& event) override;
        void sizeChanged() override;
    private:
        // A slot bitmap and what it was written for.
        struct SlotSpectrum
        {
            Graphics::Bitmap bitmap{};
            bool valid{ false };
            Lightness lightness{};   // what it was written at, which sets the lightness floor
            SlotSpan span{};
        };
    private:
        [[nodiscard]] float& channelValueIn(Hsl& color) const;
        void bindChannelValue();
        void rebuildSlotBitmap(Graphics::Bitmap& bitmap, IntSize bitmapSize, SlotSpan span,
            const PaintEvent& event);
        void paintNotch(PaintEvent& event, const FloatRect& slotRect, SlotSpan span) const;
    private:
        inline static Hsl s_nullColor{ 0.6f, 0.5f, 0.5f };
        // The notch marking the value the slider was given, in design units.
        static constexpr float k_notchHalfWidth = 3.0f;
        static constexpr float k_notchHeight = 3.0f;
        static constexpr float k_notchGap = 1.0f;
        std::function<void(Hsl&)> m_adjustSlotColor;
        SlotSpectrum m_slot{};       // the slider's own slot, over the whole range
        SlotSpectrum m_spanSlot{};   // a slot over part of the range, drawn for a finer slider
        Hsl* m_editedColor{ &s_nullColor };
        // Set by setEditedHue: the number the caller owns, and the color this shows it as. The
        // pair below is what m_editedColor points at while a hue is bound, so everything the
        // slider draws goes on working from a whole color.
        float* m_boundHue{ nullptr };
        Hsl m_displayColor{};
        HslChannel m_channel{};
        float* m_channelValue{ nullptr };
        float m_notchValue{};
    };

    // Updates the other sliders when one color channel changes. See Controls#colorslidergroup
    export class ColorSliderGroup : public EventComponent
    {
    public:
        ColorSliderGroup(std::initializer_list<ColorSlider*> sliders);
    public:
        DECLARE_EVENT(SliderChangeEvent, OnChange, onChange)
    private:
        std::vector<ColorSlider*> m_sliders;
    };


    //----------------------------------------------------------------------------


    // ColorSlider

    template<typename ...Args>
    ColorSlider::ColorSlider(const CreateParams& params, Args&&... args)
        :
        Slider{ params, std::forward<Args>(args)... }
    {
        // Which channel of the color the slider moves.
        setChannel(READ_PROPERTY(HslChannel, HslChannel::Hue));
        // The color the slider moves a channel of, owned by the caller.
        BIND_PROPERTY_VALUE(EditedColor, setEditedColor);
    }
}
