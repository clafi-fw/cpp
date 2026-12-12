module ClaFi.Controls.ColorEditDialog;

import ClaFi.StdActions.Transfer;
import ClaFi.StdActions;

import ClaFi.Controls.ColorSlider;
import ClaFi.Controls.ColorSpelling;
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

        void copyColorRepresentations(Control& owner, const Color color, const Hsl& hsl, const ColorSpelling spelling,
            const InputStamp stamp)
        {
            Transfer::Source source{};
            source.add<Transfer::ClaFiHsl>(hsl);
            source.add<Transfer::PlainText>(spell(color, spelling));

            constexpr int k_swatchSide = 32;
            Graphics::Bitmap swatch{ IntSize{ k_swatchSide, k_swatchSide } };
            std::fill_n(swatch.data(), k_swatchSide * k_swatchSide, color);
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
        void writeValue(Text&, EventPhase) const;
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

    void ColorEditor::OpacitySlider::writeValue(Text& text, const EventPhase phase) const
    {
        const float percent = phase == EventPhase::Calculate ? 100.0f : alpha() * 100.0f / 255.0f;
        text << std::format(L"{:.2f}%", percent);
    }

    void ColorEditor::OpacitySlider::writeValueTooltip(Text& text, const EventPhase phase) const
    {
        writeValue(text, phase);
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

    void copyColor(Control& owner, const Color color, const ColorSpelling spelling, const InputStamp stamp)
    {
        copyColorRepresentations(owner, color, Hsl{ color }, spelling, stamp);
    }

    ColorEditor::ColorEditor(const CreateParams& params, const std::wstring_view title,
        const ColorSpelling spelling, ColorEditDialog* dialog)
        :
        Panel{ params, Padding{ 0.0f }, Spacing{ 0.0f } },
        m_spelling{ spelling },
        m_dialog{ dialog },
        m_scrollBox{ dialog ? nullptr : &createBody<ScrollBox>(
            ScrollBars::Both, Spacing{ 4.0f }, Padding{ 4.0f }
        ) },
        m_column{ m_scrollBox
            ? m_scrollBox->createBody<StackPanel>(
                Elements::TextBox, WordWrap::No, Padding{ k_contentPadding },
                Orientation::Vertical, Spacing{ k_rowSpacing })
            : createBody<Panel>(
                Elements::Page, Radius{ 0.0f }, Padding{ k_contentPadding }
            ).createBody<StackPanel>(Orientation::Vertical, Spacing{ k_rowSpacing }) },
        m_preview{ m_column.add<Preview>(
            m_color,
            MinSize{ k_previewWidth, k_previewHeight },
            MaxSize{ k_maxFloat, k_previewHeight },
            Padding{ k_barInset }
        ) },
        // On the bar, in the middle of it, once the color has moved off it - see colorChanged.
        m_originalSample{ m_preview.createBody<Label>(
            sampleCaption(m_original),
            HorizontalAlign::Center,
            VerticalAlign::Center
        ) },
        m_hue{ addRow<ColorSlider>(L"Hue", EditedColor{ m_editedHsl }, HslChannel::Hue) },
        m_saturation{ addRow<ColorSlider>(L"Saturation", EditedColor{ m_editedHsl }, HslChannel::Saturation) },
        m_lightness{ addRow<ColorSlider>(L"Lightness", EditedColor{ m_editedHsl }, HslChannel::Lightness) },
        m_opacity{ addRow<OpacitySlider>(L"Opacity", m_color) },
        m_linker{ &m_hue.slider, &m_saturation.slider, &m_lightness.slider }
    {
        addCopyBar();
        if (m_dialog)
        {
            createTopBar<DialogCaption>(Elements::SectionHeader, Radius{ 0.0f },
                Padding{ k_barPaddingX, k_barPaddingY }, Text{ title });
        }
        else if (!title.empty())
        {
            createTopBar<Label>(Elements::SectionHeader, Radius{ 0.0f },
                Padding{ k_barPaddingX, k_barPaddingY }, Text{ title });
        }
        m_originalSample.setVisible(false);
        m_linker.onChange([this](SliderChangeEvent&) {
            colorChanged();
        });
        m_opacity.slider.onChange([this](SliderChangeEvent&) {
            const ColorByte alpha = m_opacity.slider.alpha();
            m_editedHsl.opacity = alpha == m_original.alpha ? m_originalHsl.opacity : alpha / 255.0f;
            colorChanged();
        });
        onGetActionState([](GetActionStateEvent& event) {
            if (&event.action == &StdActions::copy)
            {
                event.claim({ .enabled = true });
            }
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &StdActions::copy)
            {
                copy(event.stamp);
            }
        });
        writeValues();
    }

    void ColorEditor::addCopyBar()
    {
        StackPanel& answers = m_scrollBox
            ? m_scrollBox->createCorner<StackPanel>(
                Orientation::Horizontal, ItemSizing::Equal, Padding{ 0.0f }, Spacing{ k_answerSpacing })
            : createBottomBar<Panel>(
                Elements::ToolBar, Radius{ 0.0f }, Padding{ k_barPaddingX, k_barPaddingY }
            ).createBody<StackPanel>(Orientation::Horizontal, ItemSizing::Equal, Spacing{ k_answerSpacing });
        Button& copyButton = answers.add<Button>(
            L"Copy",
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            OnEvent{ [this](ClickEvent& event) {
                copy(event.stamp);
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
            m_spellingPicker = &answers.add<ColorSpellingPicker>(m_color, m_spelling,
                [this](const ColorSpelling spelling) { setSpelling(spelling); });
            copyButton.setMinSize(m_spellingPicker->minSize());
        }
    }

    void ColorEditor::setColor(const Color color)
    {
        setOriginal(color, Hsl{ color });
    }

    void ColorEditor::setColor(const Hsl& color)
    {
        setOriginal(color.toColor(), color);
    }

    bool ColorEditor::edited() const
    {
        return m_color.alpha != m_original.alpha || !sameHsl(m_editedHsl, m_originalHsl);
    }

    void ColorEditor::setSpelling(const ColorSpelling spelling)
    {
        if (m_spelling == spelling)
        {
            return;
        }
        m_spelling = spelling;
        writeSpelling();
        emitEvent<ColorSpellingChangeEvent>(*this);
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

        FloatRect ring = bounds;
        ring.inflate(-event.scaleF(k_ringInset));
        const float stroke = event.scaleF(k_ringStroke);
        event.canvas().drawRoundedRectangle(ring, radius, radius, m_shown, stroke);

        FloatRect bar = bounds;
        bar.inflate(-event.scaleF(k_barInset));
        event.canvas().fillRoundedRectangle(bar, radius, radius, m_shown);
    }

    template<typename TSlider>
    void ColorEditor::Row<TSlider>::writeValue() const
    {
        Text reading{};
        slider.writeValue(reading, EventPhase::Paint);
        value.text() = std::move(reading);
        value.invalidate();
    }

    template<typename TSlider, typename... Args>
    ColorEditor::Row<TSlider> ColorEditor::addRow(const std::wstring_view name, Args&&... args)
    {
        Panel& row = m_column.add<Panel>(
            Padding{ 0.0f },
            Spacing{ k_cellSpacing }
        );
        StackPanel& labels = row.createLeftBar<StackPanel>(
            Orientation::Horizontal,
            Spacing{ k_cellSpacing }
        );
        labels.add<Label>(
            Text{ name },
            MinSize{ k_nameWidth, 0.0f },
            MaxSize{ k_nameWidth, k_maxFloat },
            VerticalTextAnchor::Center
        );
        // **The reading owns its layout**: it is a different text on every move of the slider.
        auto& value = labels.add<WithTextLayout<Label>>(
            MinSize{ k_valueWidth, 0.0f },
            MaxSize{ k_valueWidth, k_maxFloat },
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
        return { slider, value };
    }

    void ColorEditor::setOriginal(const Color color, const Hsl& hsl)
    {
        if (m_scrollBox)
        {
            m_scrollBox->scrollToBegin();
        }
        m_original = color;
        m_color = color;
        m_originalHsl = hsl;
        m_editedHsl = hsl;
        for (ColorSlider* slider : { &m_hue.slider, &m_saturation.slider, &m_lightness.slider })
        {
            slider->trackingValueChanged();
            slider->invalidateSlot();
        }
        m_opacity.slider.setPosition(color.alpha, false);
        m_opacity.slider.invalidate();
        m_originalSample.text() = sampleCaption(color);
        m_originalSample.setVisible(false);
        m_preview.invalidate();
        writeValues();
    }

    void ColorEditor::colorChanged()
    {
        m_color = sameHsl(m_editedHsl, m_originalHsl) ? m_original : m_editedHsl.toColor();
        m_color.alpha = m_opacity.slider.alpha();
        m_opacity.slider.invalidate();
        m_originalSample.setVisible(edited());
        m_preview.invalidate();
        writeValues();

        if (m_dialog)
        {
            ColorEditEvent event{ *m_dialog };
            m_dialog->emitEvent(event);
        }
    }

    void ColorEditor::copy(const InputStamp stamp)
    {
        copyColorRepresentations(*this, m_color, m_editedHsl, m_spelling, stamp);
    }

    void ColorEditor::writeValues()
    {
        m_hue.writeValue();
        m_saturation.writeValue();
        m_lightness.writeValue();
        m_opacity.writeValue();
        writeSpelling();
    }

    void ColorEditor::writeSpelling()
    {
        if (m_spellingPicker)
        {
            m_spellingPicker->setReadout(m_color, m_spelling);
        }
    }

    ColorEditDialog::ColorEditDialog(Control& owner, const std::wstring_view title,
        const Color original, const ColorSpelling spelling)
        :
        ColorEditForm{
            owner.appContext(),
            WindowRole::Menu,
            &owner,
            Elements::Menu,
            // Clicked and hovered, never focused: the sliders and the answers carry the focus
            // themselves, the way a message box's text and answers do.
            ClickTarget::Self,
            MouseFocus::Keep,
            // The bars run up to the border, which the window draws around this root, and meet.
            Padding{ 0.0f },
            Spacing{ 0.0f }
        },
        m_editor{ createBody<ColorEditor>(title, spelling, this) }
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
            setDropdownClearance(1.0f);
            setPlacement(FormPlacement::BottomLeft, owner->boundsInForm());
        }
        ColorEditForm::execute();
    }
}
