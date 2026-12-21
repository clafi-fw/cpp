module ClaFi.Controls.ColorEditDialog;

import ClaFi.StdActions.Transfer;
import ClaFi.StdActions;

import ClaFi.Controls.ColorSlider;
import ClaFi.Controls.ColorTextFormat;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Button;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.SliderBase;

import ClaFi.Core.Foundation;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Transfer.Source;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Png;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Controls.DialogTitle;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        constexpr float k_previewRadius = 6.0f;
        constexpr float k_ringStroke = 1.5f;
        constexpr float k_sampleSwatch = 12.0f;
        constexpr float k_sampleGap = 6.0f;

        [[nodiscard]] bool sameHsl(const Hsl& first, const Hsl& second)
        {
            return first.hue == second.hue
                && first.saturation == second.saturation
                && first.lightness == second.lightness;
        }

        // The word with a swatch before it, both in the color: a solid shape reads truer than
        // the strokes of the letters.
        [[nodiscard]] Text sampleCaption(const Color original)
        {
            const InTextIcon swatch{ k_sampleSwatch, [original](DrawIconEvent& event) {
                event.canvas().fillCircle(event.iconCenter(), event.iconWidth() / 2.0f, original);
            } };
            return Text{ swatch, Space{ k_sampleGap }, ColoredText{ original.fullyOpaque(), L"Original" } };
        }

        void copyColorRepresentations(Control& owner, const Color color, const Hsl& hsl,
            const ColorTextFormat colorFormat, const InputStamp stamp)
        {
            Transfer::Source source{};
            source.add<Transfer::ClaFiHsl>(hsl);
            source.add<Transfer::PlainText>(formatColor(color, colorFormat));

            constexpr int k_swatchSide = 32;
            Graphics::Bitmap swatch{ IntSize{ k_swatchSide, k_swatchSide } };
            swatch.pixelView().fill(color);
            if (std::optional<std::string> png = Graphics::encodePng(swatch))
            {
                source.add<Transfer::Png>(std::move(*png));
            }
            owner.formContext().clipboard().set(std::move(source), stamp);
        }
    }

    class ColorEditor::OpacitySlider : public Slider
    {
    public:
        template<typename... Args>
        OpacitySlider(const CreateParams& params, const Color& shown, Args&&... args)
            :
            Slider{ params, std::forward<Args>(args)... },
            m_shown{ shown }
        {
            setMaxPosition(255.0f);
            setPosition(shown.alpha, false);
        }
    public:
        [[nodiscard]] ColorByte alpha() const;
        void appendValueText(Text&, EventPhase) const;
    protected:
        void writeValueTooltip(Text&, EventPhase) const override;
        void paintSlot(PaintEvent&, const FloatRect&, SlotSpan) override;
        Color thumbColor(PaintEvent&, FloatPoint&) override;
    private:
        const Color& m_shown;
    };

    ColorByte ColorEditor::OpacitySlider::alpha() const
    {
        return static_cast<ColorByte>(std::round(position()));
    }

    void ColorEditor::OpacitySlider::appendValueText(Text& text, const EventPhase phase) const
    {
        const float percent = phase == EventPhase::Calculate ? 100.0f : alpha() * 100.0f / 255.0f;
        text << std::format(L"{:.2f}%", percent);
    }

    void ColorEditor::OpacitySlider::writeValueTooltip(Text& text, const EventPhase phase) const
    {
        appendValueText(text, phase);
    }

    void ColorEditor::OpacitySlider::paintSlot(PaintEvent& event, const FloatRect& slotRect,
        const SlotSpan span)
    {
        const float radius = slotRect.height() / 2.0f;
        event.canvas().fillRoundedRectangle(slotRect, radius, radius, event.textRgb(InkGrade::Muted));
        event.canvas().fillRoundedRectangle(slotRect, radius, radius, Graphics::LinearGradient::Simple(
            slotRect.topLeft(), slotRect.topRight(),
            m_shown.withOpacity(span.begin), m_shown.withOpacity(span.end)));
        paintSlotBorder(event, slotRect, radius);
    }

    Color ColorEditor::OpacitySlider::thumbColor(PaintEvent&, FloatPoint&)
    {
        return m_shown;
    }

    void copyColor(Control& owner, const Color color, const ColorTextFormat colorFormat,
        const InputStamp stamp)
    {
        copyColorRepresentations(owner, color, Hsl{ color }, colorFormat, stamp);
    }

    ColorEditor::ColorEditor(const CreateParams& params, const std::wstring_view title,
        const ColorTextFormat colorFormat, ColorEditDialog* dialog)
        :
        Panel{ params, Padding{ 0.0f }, Spacing{ 0.0f } },
        m_colorTextFormat{ colorFormat },
        m_dialog{ dialog },
        m_scrollBox{ dialog ? nullptr : &createBody<ScrollBox>(
            ScrollBars::Both, Spacing{ 4.0f }, Padding{ 4.0f }
        ) },
        m_contentColumn{ m_scrollBox
            ? m_scrollBox->createBody<StackPanel>(
                Elements::TextBox, WordWrap::No, Padding{ k_contentPadding },
                Orientation::Vertical, Spacing{ k_rowSpacing })
            : createBody<Panel>(
                Elements::Page, Radius{ 0.0f }, Padding{ k_contentPadding }
            ).createBody<StackPanel>(Orientation::Vertical, Spacing{ k_rowSpacing }) },
        m_preview{ m_contentColumn.add<Preview>(
            m_editedColor,
            FixedHeight{ k_previewHeight, k_previewWidth },
            Padding{ k_barInset }
        ) },
        // Show the original color on the preview bar while the sliders differ from it.
        m_originalColorLabel{ m_preview.createBody<Label>(
            sampleCaption(m_originalColor),
            HorizontalAlign::Center,
            VerticalAlign::Center
        ) },
        m_hueRow{ addSliderRow<ColorSlider>(
            L"Hue", EditedColor{ m_editedHsl }, HslChannel::Hue) },
        m_saturationRow{ addSliderRow<ColorSlider>(
            L"Saturation", EditedColor{ m_editedHsl }, HslChannel::Saturation) },
        m_lightnessRow{ addSliderRow<ColorSlider>(
            L"Lightness", EditedColor{ m_editedHsl }, HslChannel::Lightness) },
        m_opacityRow{ addSliderRow<OpacitySlider>(L"Opacity", m_editedColor) },
        m_hslSliders{ &m_hueRow.slider, &m_saturationRow.slider, &m_lightnessRow.slider }
    {
        addCopyBar();
        if (m_dialog)
        {
            createTopBar<DialogCaption>(Elements::SectionHeader, Radius{ 0.0f },
                k_dialogBarPadding, Text{ title });
        }
        else if (!title.empty())
        {
            createTopBar<Label>(Elements::SectionHeader, Radius{ 0.0f },
                k_dialogBarPadding, Text{ title });
        }
        m_originalColorLabel.hide();
        m_hslSliders.onChange(this, &ColorEditor::applySliderValues);
        m_opacityRow.slider.onChange([this](SliderChangeEvent&) {
            const ColorByte alpha = m_opacityRow.slider.alpha();
            m_editedHsl.opacity = alpha == m_originalColor.alpha
                ? m_originalHsl.opacity : alpha / 255.0f;
            applySliderValues();
        });
        bindAction(*this, StdActions::copy, [] { return true; }, [this](ActionClickEvent& event) {
            copyCurrentColor(event.stamp);
        });
        updateReadouts();
    }

    void ColorEditor::addCopyBar()
    {
        StackPanel& answers = m_scrollBox
            ? m_scrollBox->createCorner<DialogAnswers>()
            : createBottomBar<DialogAnswerBar>().buttons();
        Button& copyButton = answers.add<Button>(
            L"Copy",
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            OnEvent{ [this](ClickEvent& event) {
                copyCurrentColor(event.stamp);
            } }
        );
        if (m_dialog)
        {
            answers.add<Button>(
                L"Close",
                VerticalTextAnchor::Center,
                HorizontalTextAnchor::Center,
                OnEvent{ [](ClickEvent& event) {
                    event.closeForm();
                } }
            );
        }
        else
        {
            m_formatPicker = &answers.add<ColorTextFormatPicker>(m_editedColor, m_colorTextFormat,
                [this](const ColorTextFormat colorFormat) { setColorTextFormat(colorFormat); });
            copyButton.setMinSize(m_formatPicker->minSize());
        }
    }

    void ColorEditor::setColor(const Color color)
    {
        resetToColor(color, Hsl{ color });
    }

    void ColorEditor::setColor(const Hsl& color)
    {
        resetToColor(color.toColor(), color);
    }

    bool ColorEditor::hasColorEdits() const
    {
        return m_editedColor.alpha != m_originalColor.alpha || !sameHsl(m_editedHsl, m_originalHsl);
    }

    void ColorEditor::setColorTextFormat(const ColorTextFormat colorFormat)
    {
        if (m_colorTextFormat == colorFormat)
        {
            return;
        }
        m_colorTextFormat = colorFormat;
        updateFormatPickerReadout();
        emitEvent<ColorTextFormatChangeEvent>(*this);
    }

    // Preview

    void ColorEditor::Preview::paintSurface(PaintEvent& event)
    {
        Panel::paintSurface(event);

        const FloatRect bounds = event.controlBounds();
        const float radius = event.scaleF(k_previewRadius);

        const Color black = { 0, 0, 0 };
        const Color white = { 255, 255, 255 };
        event.canvas().fillLeftRightGradientRectangle(bounds, black, white);

        const FloatRect ring = bounds.inflated(-event.scaleF(k_ringInset));
        const float stroke = event.scaleF(k_ringStroke);
        event.canvas().drawRoundedRectangle(ring, radius, radius, m_shown, stroke);

        const FloatRect bar = bounds.inflated(-event.scaleF(k_barInset));
        event.canvas().fillRoundedRectangle(bar, radius, radius, m_shown);
    }

    template<typename TSlider>
    void ColorEditor::SliderRow<TSlider>::updateValueLabel() const
    {
        Text reading{};
        slider.appendValueText(reading, EventPhase::Paint);
        valueLabel.setDisplayText(std::move(reading), TextRefresh::Paint);
    }

    template<typename TSlider, typename... Args>
    ColorEditor::SliderRow<TSlider> ColorEditor::addSliderRow(
        const std::wstring_view name, Args&&... args)
    {
        Panel& row = m_contentColumn.add<Panel>(
            Padding{ 0.0f },
            Spacing{ k_cellSpacing }
        );
        StackPanel& labels = row.createLeftBar<StackPanel>(
            Orientation::Horizontal,
            Spacing{ k_cellSpacing }
        );
        labels.add<Label>(
            Text{ name },
            FixedWidth{ k_nameWidth },
            VerticalTextAnchor::Center
        );
        // **The reading owns its layout**: it is a different text on every move of the slider.
        auto& valueLabel = labels.add<LabelWithTextLayout>(
            FixedWidth{ k_valueWidth },
            WordWrap::No,
            HorizontalTextAnchor::Right,
            VerticalTextAnchor::Center
        );
        TSlider& slider = row.createBody<TSlider>(
            std::forward<Args>(args)...,
            HorizontalAlign::Fill,
            MinSize{ k_sliderWidth, 0.0f },
            SliderButtonMark::PlusMinus
        );
        return { slider, valueLabel };
    }

    void ColorEditor::resetToColor(const Color color, const Hsl& hsl)
    {
        if (m_scrollBox)
        {
            m_scrollBox->resetScrollPosition();
        }
        m_originalColor = color;
        m_editedColor = color;
        m_originalHsl = hsl;
        m_editedHsl = hsl;
        for (ColorSlider* slider : {
            &m_hueRow.slider, &m_saturationRow.slider, &m_lightnessRow.slider })
        {
            slider->syncFromChannel();
            slider->invalidateColorRamps();
        }
        m_opacityRow.slider.setPosition(color.alpha, false);
        m_opacityRow.slider.invalidate();
        m_originalColorLabel.text() = sampleCaption(color);
        m_originalColorLabel.hide();
        m_preview.invalidate();
        updateReadouts();
    }

    void ColorEditor::applySliderValues()
    {
        const Color rgb = sameHsl(m_editedHsl, m_originalHsl)
            ? m_originalColor : m_editedHsl.toColor();
        m_editedColor = rgb.withAlpha(m_opacityRow.slider.alpha());
        m_opacityRow.slider.invalidate();
        m_originalColorLabel.setVisible(hasColorEdits());
        m_preview.invalidate();
        updateReadouts();

        if (m_dialog)
        {
            m_dialog->emitEvent<ColorEditEvent>(*m_dialog);
        }
    }

    void ColorEditor::copyCurrentColor(const InputStamp stamp)
    {
        copyColorRepresentations(*this, m_editedColor, m_editedHsl, m_colorTextFormat, stamp);
    }

    void ColorEditor::updateReadouts()
    {
        m_hueRow.updateValueLabel();
        m_saturationRow.updateValueLabel();
        m_lightnessRow.updateValueLabel();
        m_opacityRow.updateValueLabel();
        updateFormatPickerReadout();
    }

    void ColorEditor::updateFormatPickerReadout()
    {
        if (m_formatPicker)
        {
            m_formatPicker->setReadout(m_editedColor, m_colorTextFormat);
        }
    }

    ColorEditDialog::ColorEditDialog(Control& owner, const std::wstring_view title,
        const Color original, const ColorTextFormat colorFormat)
        :
        MenuDialog{ owner },
        m_editor{ createBody<ColorEditor>(title, colorFormat, this) }
    {
        m_editor.setColor(original);
        setAutoFit(AutoFit::Yes);
        setUserResizable(true);
    }

    void ColorEditDialog::execute()
    {
        // Under the control the color was raised from. The target is tested rather than
        // assumed: FormBase accepts a popup with no target at all.
        if (const Control* owner = popupTarget())
        {
            placeUnder(*owner, { .matchAnchorWidth = false });
        }
        MenuDialog::execute();
    }
}
