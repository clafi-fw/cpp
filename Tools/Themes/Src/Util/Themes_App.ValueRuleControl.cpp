module Themes_App.ValueRuleControl;

import Themes_App.RuleSlider;
import Themes_App.RuleText;
import Themes_App.Utils;

import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.LabeledDivider;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.StdLib;

namespace Themes_App
{
    namespace
    {
        // The operations the popup offers as tiles, in the order they read.
        constexpr std::array k_tileOperations{
            ColorRuleOp::Offset,
            ColorRuleOp::Scale,
            ColorRuleOp::Set
        };

        // A value as it would be typed over the face: its mark and its number.
        [[nodiscard]] std::wstring typedValue(const ColorRuleValue& rule)
        {
            const float value = rule.value();
            switch (rule.operation())
            {
                case ColorRuleOp::Offset:
                    return std::format(L"{:+.2f}", value);
                case ColorRuleOp::Scale:
                    return std::format(L"\u00D7{:.2f}", value);
                case ColorRuleOp::Set:
                    return std::format(L"={:.2f}", value);
                case ColorRuleOp::NoChange:
                    break;
            }
            return {};
        }

        // The operation's glyph on a blob in the muted spot ink, shaped as the hue popup's.
        void drawOperationBlob(DrawIconEvent& event, const ColorRuleOp operation)
        {
            const FloatRect& blob = event.iconRect();
            const float radius = blob.height() * k_blobCornerShare;
            const Color spot = event.spotRgb(InkGrade::Muted);
            event.canvas().fillRoundedRectangle(blob, radius, radius, spot);

            drawBlobGlyph(event.controlContext(), blob, valueOperationSymbol(operation, 0.0f));
        }
    }

    // The three operations as tiles, a slider for the value, and the Clear and Close commands.
    // A value that may only be set has nothing to pick and nothing to clear: the slider and Close.
    class ValueRulePopup : public RulePopup
    {
    public:
        ValueRulePopup(const CreateParams&, ValueRuleControl&);
    public:
        [[nodiscard]] const ValueRuleControl& owner() const { return m_owner; }
        void selectOperation(ColorRuleOp);
    private:
        void bindSliderToRule();
        void refreshOperationTilesAndSlider();
    private:
        ValueRuleControl& m_owner;
        RuleSlider* m_slider{};
        std::vector<Control*> m_operationTilesAndSlider{};
    };

    // One operation in the popup: its mark on a blob over the value it gives the rule.
    class ValueOperationTile : public RadioButton
    {
    public:
        ValueOperationTile(const CreateParams&, ValueRulePopup&, ColorRuleOp);
    protected:
        void adjustText(AdjustTextEvent&) const override;
        void drawIcon(DrawIconEvent&) override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
    private:
        ValueRulePopup& m_popup;
        ColorRuleOp m_operation;
    };

    // ValueRuleControl

    void ValueRuleControl::bind(ColorRuleValue& value, const RuleChannel channel,
        OnGetRuleBase ruleBaseProvider, OnValueRuleChanged onChanged,
        const ValueRuleOperations operations, Text stepName)
    {
        m_ruleValue = &value;
        m_channel = channel;
        m_ruleBaseProvider = std::move(ruleBaseProvider);
        m_onValueRuleChanged = std::move(onChanged);
        m_allowedOperations = operations;
        m_stepName = std::move(stepName);
        invalidate();
    }

    bool ValueRuleControl::requiresSetOperation() const
    {
        return m_allowedOperations == ValueRuleOperations::SetOnly;
    }

    ColorRuleOp ValueRuleControl::operation() const
    {
        return m_ruleValue->operation();
    }

    float ValueRuleControl::normalizedValue() const
    {
        return m_ruleValue->normalizedValue();
    }

    // Another operation is another run on the face, so the row is laid out again.
    void ValueRuleControl::setOperation(const ColorRuleOp value)
    {
        if (operation() == value)
            return;
        m_ruleValue->setOperation(value);
        invalidateFormAlign();
        notifyRuleChange(EditPhase::Settled);
    }

    // A value that may only be set is a stated one from its first move, whatever an older theme
    // left on it - otherwise one left at No change could never be moved at all.
    void ValueRuleControl::setNormalizedValue(const float value, const EditPhase phase)
    {
        if (requiresSetOperation() && operation() != ColorRuleOp::Set)
        {
            m_ruleValue->setOperation(ColorRuleOp::Set);
            invalidateFormAlign();
        }
        m_ruleValue->setNormalizedValue(value);
        notifyRuleChange(phase);
    }

    EditorAccess ValueRuleControl::editorAccess() const
    {
        return m_ruleValue ? EditorAccess::Editable : EditorAccess::None;
    }

    void ValueRuleControl::showDropdown(Control&)
    {
        if (!m_ruleValue)
            return;
        dropPopup<ValueRulePopup>(form(), *this);
    }

    void ValueRuleControl::adjustMainText(AdjustTextEvent& event) const
    {
        if (m_ruleValue)
            writeValueRule(event.text, *m_ruleValue, RuleTextStyle::Editor);
    }

    void ValueRuleControl::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_ruleValue)
            event.text << operationName(operation());
        DropdownControlBase::nestedAdjustTooltip(event);
    }

    void ValueRuleControl::getEditorText(Text& text) const
    {
        if (m_ruleValue)
            text << typedValue(*m_ruleValue);
    }

    // A value left as it reads is not taken, or the two decimals it shows would round the rule.
    // One that may only be set reads a bare number as a stated value, and refuses every other
    // mark and an empty text, which would clear it.
    void ValueRuleControl::acceptEditorText(AcceptEditEvent& event)
    {
        if (!m_ruleValue)
            return;
        std::wstring_view enteredText = event.text.plainText();
        trim(enteredText);
        if (enteredText == typedValue(*m_ruleValue))
            return;
        if (enteredText.empty())
        {
            if (requiresSetOperation())
                event.refuse(L"Type a value, such as 0.66.");
            else
                setOperation(ColorRuleOp::NoChange);
            return;
        }
        ColorRuleValue current = *m_ruleValue;
        if (requiresSetOperation())
            current.setOperation(ColorRuleOp::Set);
        const std::optional<ColorRuleValue> parsedRule = parseValueRuleEdit(event, current);
        if (!parsedRule.has_value())
        {
            if (!event.refused())
                event.refuse(requiresSetOperation()
                    ? L"Type a value, such as 0.66."
                    : L"Type a mark and a value, such as +0.02 or =0.66.");
            return;
        }
        if (requiresSetOperation() && parsedRule->operation() != ColorRuleOp::Set)
        {
            event.refuse(L"Only a stated value can be typed here, such as 0.66 or =0.66.");
            return;
        }
        *m_ruleValue = parsedRule.value();
        invalidateFormAlign();
        notifyRuleChange(EditPhase::Settled);
    }

    // The face is one line, so the editor grows to the right with no ceiling of its own.
    FloatPoint ValueRuleControl::editorMaxTextSize(const FloatRect&) const
    {
        return {};
    }

    void ValueRuleControl::notifyRuleChange(const EditPhase phase)
    {
        invalidate();
        if (m_onValueRuleChanged)
            m_onValueRuleChanged(phase, m_stepName);
    }

    // ValueRulePopup

    ValueRulePopup::ValueRulePopup(const CreateParams& params, ValueRuleControl& owner)
        :
        RulePopup{ params },
        m_owner{ owner }
    {
        // A single tile would be a choice of one, so a value that may only be set shows none.
        StackPanel* tileRow{};
        if (!m_owner.requiresSetOperation())
        {
            add<LabeledDivider>(
                L"Operation",
                Padding{ 0.0f, k_spacing }
            );

            tileRow = &add<StackPanel>(
                Orientation::HorizontalWrap,
                FocusPolicy::Own,
                LaneSize{ k_tileOperations.size() },
                Spacing{ k_spacing }
            );
            // The popup opens on the operation the rule names - see HueRulePopup.
            for (const ColorRuleOp operation : k_tileOperations)
            {
                ValueOperationTile& tile = tileRow->add<ValueOperationTile>(*this, operation);
                m_operationTilesAndSlider.push_back(&tile);
                if (m_owner.operation() == operation)
                    tile.makeCurrentItem();
            }
        }

        add<LabeledDivider>(
            L"Value",
            Padding{ 0.0f, k_spacing }
        );

        // The value belongs to the picked operation, so with none there is nothing to move - unless
        // the value may only be set, where moving it is what states it.
        RuleSlider& slider = add<RuleSlider>(
            ScrollButtons::No,
            HorizontalAlign::Fill,
            Padding{ 4.0f }
        );
        m_slider = &slider;
        bindSliderToRule();
        slider.setMaxPosition(1.0f);
        slider.setRelativePosition(m_owner.normalizedValue(), false);
        slider.bindEnabled([this]() {
            return m_owner.requiresSetOperation()
                || m_owner.operation() != ColorRuleOp::NoChange;
        });
        // Every tile's caption is a value the slider sets, so the row is painted again with it.
        slider.onChange([this, &slider, tileRow](SliderChangeEvent&) {
            m_owner.setNormalizedValue(slider.relativePosition(), slider.editPhase());
            bindSliderToRule();
            if (tileRow)
                tileRow->invalidate();
        });
        // The value the pointer let go of is the one it stated - said once more, settled.
        slider.onSettle([this, &slider](SliderSettleEvent&) {
            m_owner.setNormalizedValue(slider.relativePosition(), EditPhase::Settled);
        });
        m_operationTilesAndSlider.push_back(&slider);

        addCommands(!m_owner.requiresSetOperation(), [this]() {
            selectOperation(ColorRuleOp::NoChange);
        });
    }

    // The popup stays up through a pick, so the tile that lost its mark is still in view.
    void ValueRulePopup::selectOperation(const ColorRuleOp value)
    {
        m_owner.setOperation(value);
        bindSliderToRule();
        refreshOperationTilesAndSlider();
    }

    void ValueRulePopup::bindSliderToRule()
    {
        m_slider->bind(m_owner.value(), m_owner.channel(), m_owner.ruleBaseProvider());
    }

    // The ramp is drawn through the operation, so the slider is painted again as well.
    void ValueRulePopup::refreshOperationTilesAndSlider()
    {
        for (Control* item : m_operationTilesAndSlider)
        {
            item->invalidateState();
            item->invalidate();
        }
    }

    // ValueOperationTile

    // As wide as the harmony picker's tile, and as tall as the blob and its caption come to.
    ValueOperationTile::ValueOperationTile(const CreateParams& params, ValueRulePopup& popup,
        const ColorRuleOp operation)
        :
        RadioButton{ params,
            Elements::ToolButton,
            ShowSelectionOnSurface::Yes,
            ButtonLayout::TextOnly,
            //IconSize{ k_blobSize },
            //MinSize{ k_harmonyItemSize.x, k_harmonyItemSize.y },
            //MaxSize{ k_harmonyItemSize.x, k_maxFloat },
            HorizontalTextAnchor::Center,
            VerticalTextAnchor::Center
        },
        m_popup{ popup },
        m_operation{ operation }
    {
        ButtonBase::bindChoice([this]() {
            return m_popup.owner().operation() == m_operation;
        }, [this]() {
            m_popup.selectOperation(m_operation);
        }, { .propagation = StatePropagation::Stop });
    }

    // The value the rule takes under this operation, sign included - the blob holds only the mark.
    void ValueOperationTile::adjustText(AdjustTextEvent& event) const
    {
        const float value = m_popup.owner().value().value(m_operation);
        writeValueRule(event.text, ColorRuleValue{ m_operation, value }, RuleTextStyle::Editor);
    }

    void ValueOperationTile::drawIcon(DrawIconEvent& event)
    {
        drawOperationBlob(event, m_operation);
    }

    void ValueOperationTile::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        event.text << operationName(m_operation);
        RadioButton::nestedAdjustTooltip(event);
    }
}
