module ClaFi.Controls.ColorEditDialog;

import ClaFi.Controls.ColorSlider;
import ClaFi.Controls.ColorSpelling;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Button;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.SliderBase;

import ClaFi.Core.Foundation;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Transfer.Source;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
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
                && first.luminosity == second.luminosity;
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
    }

    class ColorEditDialog::OpacitySlider : public Slider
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
        void writeValue(Text&, EventPhase) const;
    protected:
        void writeValueTooltip(Text&, EventPhase) const override;
        void paintSlot(PaintEvent&, const FloatRect&, SlotSpan) override;
        Color thumbColor(PaintEvent&, FloatPoint&) override;
    private:
        const Color& m_shown;
    };

    ColorByte ColorEditDialog::OpacitySlider::alpha() const
    {
        return static_cast<ColorByte>(std::round(position()));
    }

    void ColorEditDialog::OpacitySlider::writeValue(Text& text, const EventPhase phase) const
    {
        const float percent = phase == EventPhase::Calculate ? 100.0f : alpha() * 100.0f / 255.0f;
        text << std::format(L"{:.2f}%", percent);
    }

    void ColorEditDialog::OpacitySlider::writeValueTooltip(Text& text, const EventPhase phase) const
    {
        writeValue(text, phase);
    }

    void ColorEditDialog::OpacitySlider::paintSlot(PaintEvent& event, const FloatRect& slotRect,
        const SlotSpan span)
    {
        const float radius = slotRect.height() / 2.0f;
        event.canvas().fillRoundedRectangle(slotRect, radius, radius, event.textRgb(InkGrade::Muted));
        event.canvas().fillRoundedRectangle(slotRect, radius, radius, Graphics::LinearGradient::Simple(
            slotRect.topLeft(), slotRect.topRight(),
            m_shown.withOpacity(span.begin), m_shown.withOpacity(span.end)));
        paintSlotBorder(event, slotRect, radius);
    }

    Color ColorEditDialog::OpacitySlider::thumbColor(PaintEvent&, FloatPoint&)
    {
        return m_shown;
    }

    // ColorEditDialog

    ColorEditDialog::ColorEditDialog(Control& owner, const std::wstring_view title,
        const Color original, const ColorSpelling spelling)
        :
        ColorEditForm{
            owner.appContext(),
            WindowRole::Menu,
            &owner,
            UiElement::Menu,
            // Clicked and hovered, never focused: the sliders and the answers carry the focus
            // themselves, the way a message box's text and answers do.
            ClickTarget::Self,
            MouseFocus::Keep,
            // The bars run up to the border, which the window draws around this root, and meet.
            Padding{ 0.0f },
            Spacing{ 0.0f }
        },
        m_original{ original },
        m_originalHsl{ original },
        m_editedHsl{ m_originalHsl },
        m_color{ original },
        m_spelling{ spelling },
        m_title{ createTopBar<DialogCaption>(
            UiElement::SectionHeader,
            Radius{ 0.0f },
            Padding{ k_barPaddingX, k_barPaddingY },
            Text{ title }
        ) },
        m_content{ createBody<Panel>(
            UiElement::Page,
            Radius{ 0.0f },
            Padding{ k_contentPadding }
        ) },
        m_column{ m_content.createBody<StackPanel>(
            Orientation::Vertical,
            Spacing{ k_rowSpacing }
        ) },
        m_preview{ m_column.add<Preview>(
            m_color,
            MinSize{ k_previewWidth, k_previewHeight },
            MaxSize{ k_maxFloat, k_previewHeight },
            Padding{ k_barInset }
        ) },
        // On the bar, in the middle of it, once the color has moved off it - see colorChanged.
        m_originalSample{ m_preview.createBody<Label>(
            sampleCaption(original),
            HorizontalAlign::Center,
            VerticalAlign::Center
        ) },
        m_hue{ addRow<ColorSlider>(L"Hue", EditedColor{ m_editedHsl }, HslChannel::Hue) },
        m_saturation{ addRow<ColorSlider>(L"Saturation", EditedColor{ m_editedHsl }, HslChannel::Saturation) },
        m_luminosity{ addRow<ColorSlider>(L"Luminosity", EditedColor{ m_editedHsl }, HslChannel::Luminosity) },
        m_opacity{ addRow<OpacitySlider>(L"Opacity", m_color) },
        m_linker{ &m_hue.slider, &m_saturation.slider, &m_luminosity.slider },
        m_answerBar{ createBottomBar<Panel>(
            UiElement::ToolBar,
            Radius{ 0.0f },
            Padding{ k_barPaddingX, k_barPaddingY }
        ) },
        m_answers{ m_answerBar.createBody<StackPanel>(
            Orientation::Horizontal,
            Spacing{ k_answerSpacing },
            ItemSizing::Equal
        ) }
    {
        // The window is whatever its rows came out as.
        setAutoFit(AutoFit::Yes);
        setUserResizable(true);
        m_originalSample.setVisible(false);
        m_linker.onChange([this](SliderChangeEvent&) {
            colorChanged();
        });
        m_opacity.slider.onChange([this](SliderChangeEvent&) {
            colorChanged();
        });
        m_answers.add<Button>(
            L"Copy",
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            OnEvent{ [this](ClickEvent& event) {
                copy(event.stamp);
            } }
        );
        m_answers.add<Button>(
            L"Close",
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            OnEvent{ [](ClickEvent& event) {
                event.closeForm();
            } }
        );
        writeValues();
    }

    bool ColorEditDialog::edited() const
    {
        return m_color.alpha != m_original.alpha || !sameHsl(m_editedHsl, m_originalHsl);
    }

    void ColorEditDialog::execute()
    {
        // Under the control the color was raised from. The target is tested rather than
        // assumed: FormBase accepts a popup with no target at all.
        if (const Control* owner = popupTarget())
        {
            setDropdownClearance(1.0f);
            setPlacement(FormPlacement::BottomLeft, owner->boundsInForm());
        }
        ColorEditForm::execute();
    }

    // Preview

    void ColorEditDialog::Preview::paintSurface(PaintEvent& event)
    {
        Panel::paintSurface(event);

        const FloatRect bounds = event.controlBounds();
        const float radius = event.scaleF(k_previewRadius);

        const Color black = { 0, 0, 0 };
        const Color white = { 255, 255, 255 };
        event.canvas().fillLeftRightGradientRectangle(bounds, black, white);

        FloatRect ring = bounds;
        ring.inflate(-event.scaleF(k_ringInset));
        const float stroke = event.scaleF(k_ringStroke);
        event.canvas().drawRoundedRectangle(ring, radius, radius, m_shown, stroke);

        FloatRect bar = bounds;
        bar.inflate(-event.scaleF(k_barInset));
        event.canvas().fillRoundedRectangle(bar, radius, radius, m_shown);
    }

    template<typename TSlider>
    void ColorEditDialog::Row<TSlider>::writeValue() const
    {
        Text reading{};
        slider.writeValue(reading, EventPhase::Paint);
        value.text() = std::move(reading);
        value.invalidate();
    }

    template<typename TSlider, typename... Args>
    ColorEditDialog::Row<TSlider> ColorEditDialog::addRow(const std::wstring_view name, Args&&... args)
    {
        StackPanel& row = m_column.add<StackPanel>(
            Orientation::Horizontal,
            Spacing{ k_cellSpacing }
        );
        row.add<Label>(
            Text{ name },
            MinSize{ k_nameWidth, 0.0f },
            MaxSize{ k_nameWidth, k_maxFloat },
            VerticalTextAnchor::Center
        );
        // **The reading owns its layout**: it is a different text on every move of the slider.
        auto& value = row.add<WithTextLayout<Label>>(
            MinSize{ k_valueWidth, 0.0f },
            MaxSize{ k_valueWidth, k_maxFloat },
            WordWrap::No,
            HorizontalTextAnchor::Right,
            VerticalTextAnchor::Center
        );
        TSlider& slider = row.add<TSlider>(
            std::forward<Args>(args)...,
            MinSize{ k_sliderWidth, 0.0f },
            SliderButtonMark::PlusMinus
        );
        return { slider, value };
    }

    void ColorEditDialog::colorChanged()
    {
        m_color = sameHsl(m_editedHsl, m_originalHsl) ? m_original : m_editedHsl.toColor();
        m_color.alpha = m_opacity.slider.alpha();
        m_opacity.slider.invalidate();
        m_originalSample.setVisible(edited());
        m_preview.invalidate();
        writeValues();

        ColorEditEvent event{ *this };
        emitEvent(event);
    }

    // **One format out**: the color as the caller spells it, which is what an application that has
    // never heard of this dialog can take.
    void ColorEditDialog::copy(const InputStamp stamp)
    {
        Transfer::Source source{};
        source.add<Transfer::PlainText>(spell(color(), m_spelling));
        formContext().clipboard().set(std::move(source), stamp);
    }

    void ColorEditDialog::writeValues()
    {
        m_hue.writeValue();
        m_saturation.writeValue();
        m_luminosity.writeValue();
        m_opacity.writeValue();
    }
}
