module ClaFi.Controls.ColorSlider;

import ClaFi.Controls.Slider;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Palette;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    void ColorSlider::invalidateColorRamps()
    {
        m_fullRangeRamp.valid = false;
        m_fineAdjustRamp.valid = false;
        invalidate();
    }

    void ColorSlider::syncFromChannel(const bool notify)
    {
        // A standalone hue lives outside the color used to draw the ramp.
        if (m_standaloneHue)
            m_hueDisplayColor.hue = *m_standaloneHue;

        setPosition(std::round(channelValue() * maxPosition()), notify);
        m_referenceValue = *m_channelValue;
    }

    void ColorSlider::appendValueText(Text& text, EventPhase phase) const
    {
        const bool measuring = phase == EventPhase::Calculate;
        switch (m_channel)
        {
        case HslChannel::Hue:
        {
            if (measuring)
                text << 360;
            else
                text << roundedHueDegreeOf(*m_channelValue);
            text << L'\xb0';
            break;
        }
        default:
            float value = measuring ? 100.0f : *m_channelValue * 100.0f;
            text << std::format(L"{0:.2f}", value) << L'%';
            break;
        }
    }

    void ColorSlider::setChannel(HslChannel value)
    {
        m_channel = value;
        static constexpr float k_maxPositions[]{ 360.0f, 300.0f, 500.0f };
        setMaxPosition(k_maxPositions[static_cast<std::size_t>(m_channel)]);
        bindChannelValue();
    }

    void ColorSlider::setEditedColor(Hsl& value)
    {
        m_editedColor = &value;
        bindChannelValue();
    }

    void ColorSlider::setEditedHue(float& value)
    {
        m_standaloneHue = &value;
        m_hueDisplayColor = paletteDisplayColor(value);
        setChannel(HslChannel::Hue);
        setEditedColor(m_hueDisplayColor);
    }

    // The paint mode sets the minimum HSL lightness of the ramp. A theme transition or a change
    // in the size of a linked slider can invalidate the spectrum without resizing its owner.
    void ColorSlider::paintSlot(PaintEvent& event, const FloatRect& slotRect, SlotSpan span)
    {
        const float radius = slotRect.height() / 2.0f;
        // The rounded ends are painted as geometry over the caps, so the bitmap carries the
        // straight middle only. Rounding the rect out rather than rounding its dimensions
        // keeps the pixel that a fractional top and a fractional bottom both touch.
        const IntRect bitmapRect = slotRect.inflated(-radius, 0.0f).roundedOut();
        const IntSize bitmapSize = bitmapRect.dimensions();
        ColorRampCache& spectrum = span == SlotSpan{} ? m_fullRangeRamp : m_fineAdjustRamp;
        if (!spectrum.valid
            || spectrum.lightness != event.lightness()
            || spectrum.span != span
            || spectrum.bitmap.size() != bitmapSize)
        {
            spectrum.valid = true;
            spectrum.lightness = event.lightness();
            spectrum.span = span;
            rebuildRampBitmap(spectrum.bitmap, bitmapSize, span, event);
        }
        Graphics::Bitmap& bitmap = spectrum.bitmap;
        if (bitmap.empty())
            return;

        // The bitmap holds whole pixels and drawBitmap copies them without resampling, so its
        // origin is the whole pixel it was sized from. A fractional origin would leave the copy
        // half a pixel off the caps drawn against the same edges.
        event.canvas().drawBitmap(bitmap, bitmapRect.topLeft().toFloat());

        // Left slot cap
        RoundedRectangleParts halfSphere{
            .bounds = slotRect,
            .radii = CornerRadii::LeftSideRound(radius),
            .sides = RectSides::All()
        };
        halfSphere.bounds.right = slotRect.left + radius;
        event.canvas().fillPartialRoundedRectangle(halfSphere, *bitmap.pixel(0, 0));
        // Right slot cap
        halfSphere.bounds.right = slotRect.right;
        halfSphere.bounds.left = slotRect.right - radius;
        halfSphere.radii = CornerRadii::RightSideRound(radius);
        event.canvas().fillPartialRoundedRectangle(
            halfSphere,
            *bitmap.pixel(bitmap.width() - 1, 0)
        );

        // Border
        paintSlotBorder(event, slotRect, radius);

        paintNotch(event, slotRect, span);
    }

    Color ColorSlider::thumbColor(PaintEvent&, FloatPoint&)
    {
        Hsl adjustedColor = *m_editedColor;
        if (m_adjustSlotColor)
            m_adjustSlotColor(adjustedColor);
        return adjustedColor.toColor().fullyOpaque();
    }

    void ColorSlider::writeValueTooltip(Text& text, EventPhase phase) const
    {
        appendValueText(text, phase);
    }

    void ColorSlider::positionChanged(SliderChangeEvent& event)
    {
        *m_channelValue = event.newPosition / maxPosition();
        // The display color is what the slider edits; the number the caller owns is what that
        // edit means, so it is written through here rather than left to be collected.
        if (m_standaloneHue)
            *m_standaloneHue = m_hueDisplayColor.hue;

        Slider::positionChanged(event);
    }

    void ColorSlider::sizeChanged()
    {
        Slider::sizeChanged();
        invalidateColorRamps();
    }

    float& ColorSlider::channelValueIn(Hsl& color) const
    {
        static constexpr std::array k_channels{ &Hsl::hue, &Hsl::saturation, &Hsl::lightness };
        return color.*k_channels[static_cast<std::size_t>(m_channel)];
    }

    void ColorSlider::bindChannelValue()
    {
        m_channelValue = &channelValueIn(*m_editedColor);
        syncFromChannel();
        invalidateColorRamps();
    }

    void ColorSlider::rebuildRampBitmap(Graphics::Bitmap& bitmap, IntSize bitmapSize,
        SlotSpan span, const PaintEvent& event)
    {
        bitmap.resize(bitmapSize);

        constexpr float maxLightness = 0.9f;
        const float minLightness = std::lerp(0.08f, 0.2f, event.lightness());

        Hsl slotColor = m_editedColor->withLightness(
            std::min(std::max(m_editedColor->lightness, minLightness), maxLightness));

        if (m_channel == HslChannel::Hue)
            slotColor.saturation = std::clamp(slotColor.saturation, 0.2f, 1.0f);

        float& sampleValue = channelValueIn(slotColor);
        const bool sliderEnabled = enabled(true);
        for (int x = 0; x < bitmapSize.x; ++x)
        {
            if (sliderEnabled || m_channel != HslChannel::Saturation)
                sampleValue = span.at(static_cast<float>(x) / static_cast<float>(bitmapSize.x));

            Hsl adjustedColor = slotColor;
            if (m_adjustSlotColor)
                m_adjustSlotColor(adjustedColor);
            Color columnColor = adjustedColor.toColor().fullyOpaque();
            // The fade takes the color and leaves the alpha at the 255 the spectrum was built
            // with, which is what the staging bitmap requires: it is premultiplied, so a pixel
            // holding straight color at partial alpha is added over the surface rather than
            // replacing it - a plausible dim spectrum on a dark form, and every channel clipped
            // to white on a light one.
            //
            // The bitmap can outlast the fade. Cache the final color so the ramp does
            // not keep an intermediate shade until the next invalidateColorRamps().
            columnColor = event.disabledFormOf(columnColor,
                (1.0f - static_cast<float>(sliderEnabled)) * event.disabledBlendAmount());
            for (int y = 0; y < bitmapSize.y; ++y)
            {
                *bitmap.pixel(x, y) = columnColor;
            }
        }
    }

    // **The value the slider was given**, marked above the slot: what a drag has moved away from,
    // and where it stands while nothing has moved. A triangle pointing at the slot, in the room
    // the thumb leaves above it. A slot over a span the value lies outside has nothing to mark.
    void ColorSlider::paintNotch(PaintEvent& event, const FloatRect& slotRect, SlotSpan span) const
    {
        const float fraction = span.fractionOf(m_referenceValue);
        if (!inRange(fraction, 0.0f, 1.0f))
            return;
        const float x = fraction * slotRect.width() + slotRect.left;
        const float half = event.scaleF(k_notchHalfWidth);
        const float bottom = slotRect.top - event.scaleF(k_notchGap);
        const float top = bottom - event.scaleF(k_notchHeight);

        Graphics::PixelPath notch{};
        notch.moveTo(x - half, top);
        notch.lineTo(x + half, top);
        notch.lineTo(x, bottom);
        notch.close();
        event.canvas().fillPath(notch, event.textRgb(InkGrade::Muted));
    }

    ColorSliderGroup::ColorSliderGroup(std::initializer_list<ColorSlider*> sliders)
        :
        m_sliders{ sliders }
    {
        for (ColorSlider* slider : m_sliders)
        {
            slider->onChange([slider, this](SliderChangeEvent& event) {
                for (ColorSlider* otherSlider : m_sliders)
                {
                    if (otherSlider == slider)
                        continue;
                    otherSlider->invalidateColorRamps();
                    if (otherSlider->channelValue() == slider->channelValue())
                        otherSlider->syncFromChannel();
                }
                emitEvent(event);
            });
        }
    }
}
