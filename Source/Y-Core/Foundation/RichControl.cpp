module ClaFi.Core.Foundation;

import :Action;
import :Control;
import :Form;
import :PaintEvent;
import :WithTextLayout;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.StdLib;

namespace ClaFi
{
    LinkClickEvent::LinkClickEvent(Control& control, std::wstring target, InputStamp stamp)
        :
        EventOf<Control>{ control },
        target{ std::move(target) },
        stamp{ stamp }
    {
    }

    void LinkClickEvent::activate(Control& sender, FormBase& source, std::wstring target, const InputStamp stamp)
    {
        LinkClickEvent event{ sender, std::move(target), stamp };
        event.dispatch(source, [&]() {
            sender.emitEvent(event);
        });
    }

    GetLinkTooltipEvent::GetLinkTooltipEvent(Control& control, std::wstring_view target,
        TextRange range, AdjustTooltipEvent& tooltip, FloatRect anchorRect)
        :
        EventOf<Control>{ control },
        target{ target },
        range{ range },
        tooltip{ tooltip }
    {
        tooltip.placement = FormPlacement::Top;
        tooltip.anchorRect = anchorRect;
    }

    void GetLinkTooltipEvent::writeDefaultTooltip() const
    {
        if (tooltip.text.empty())
        {
            tooltip.text << target;
        }
    }

    LinkContextPopupEvent::LinkContextPopupEvent(Control& control, TextLink link, ContextPopupEvent& popup)
        :
        EventOf<Control>{ control },
        target{ std::move(link.target) },
        range{ link.range },
        popup{ popup }
    {
    }

    // RichControl

    void RichControl::setDisplayText(Text value, const InvalidationScope scope)
    {
        m_text = std::move(value);
        invalidateAfterTextChange(scope);
    }

    void RichControl::setPlainDisplayText(std::wstring text, const InvalidationScope scope)
    {
        m_text = text;
        invalidateAfterTextChange(scope);
    }

    // None where the format is empty, so the cache keys an unformatted text the one way.
    const TextFormat* RichControl::textFormat() const
    {
        return m_textFormat.empty() ? nullptr : &m_textFormat;
    }

    void RichControl::setStyle(const OptionalElementIndex value)
    {
        m_style = value;
        if (m_style)
            takeStyleMetrics(styleMetrics(*m_style));
    }

    void RichControl::setStyle(const ElementId id)
    {
        setStyle(appContext().elements().indexOf(id));
    }

    void RichControl::setMetrics(const ControlMetrics& value)
    {
        m_metrics = value;
        m_statedMetrics = MetricsFields::every();
    }

    void RichControl::setPadding(const Padding value)
    {
        m_metrics.padding = value;
        m_statedMetrics.add(MetricsField::Padding);
    }

    void RichControl::setSpacing(const Spacing value)
    {
        m_metrics.spacing = value;
        m_statedMetrics.add(MetricsField::Spacing);
    }

    void RichControl::setMinSize(const MinSize value)
    {
        m_metrics.minSize = value;
        m_statedMetrics.add(MetricsField::MinSize);
    }

    void RichControl::setPreferredSize(const PreferredSize value)
    {
        m_metrics.preferredSize = value;
        m_statedMetrics.add(MetricsField::PreferredSize);
    }

    void RichControl::setPreferredWidth(const float value)
    {
        setPreferredSize({ value, m_metrics.preferredSize.y });
    }

    void RichControl::setPreferredHeight(const float value)
    {
        setPreferredSize({ m_metrics.preferredSize.x, value });
    }

    void RichControl::setMaxSize(const MaxSize value)
    {
        m_metrics.maxSize = value;
        m_statedMetrics.add(MetricsField::MaxSize);
    }

    void RichControl::applyFixedWidth(const FixedWidth size)
    {
        setMinSize({ size.width, size.minHeight });
        setMaxSize({ size.width, size.maxHeight });
    }

    void RichControl::applyFixedHeight(const FixedHeight size)
    {
        setMinSize({ size.minWidth, size.height });
        setMaxSize({ size.maxWidth, size.height });
    }

    void RichControl::setFixedWidth(const float value)
    {
        applyFixedWidth({ value, m_metrics.minSize.y, m_metrics.maxSize.y });
    }

    void RichControl::setFixedHeight(const float value)
    {
        applyFixedHeight({ value, m_metrics.minSize.x, m_metrics.maxSize.x });
    }

    void RichControl::setFixedSize(const FixedSize value)
    {
        setMinSize(value);
        setMaxSize(value);
    }

    void RichControl::setBorder(const Thickness value)
    {
        m_metrics.border = value;
        m_statedMetrics.add(MetricsField::Border);
    }

    void RichControl::setRadius(const float value)
    {
        m_metrics.radius = value;
        m_statedMetrics.add(MetricsField::Radius);
    }

    void RichControl::setWindowShadow(const WindowShadow& value)
    {
        m_metrics.shadow = value;
        m_statedMetrics.add(MetricsField::ShadowBlur);
        m_statedMetrics.add(MetricsField::ShadowOffset);
        m_statedMetrics.add(MetricsField::ShadowSpread);
        m_statedMetrics.add(MetricsField::ShadowOpacity);
    }

    void RichControl::adjustMetrics(AdjustMetricsEvent& event) const
    {
        event.metrics = m_metrics;
    }

    void RichControl::adjustPaint(AdjustPaintEvent& event)
    {
        if (m_style)
            event.setColorRules(*m_style);
        Control::adjustPaint(event);
    }

    void attachAction(Action& action, RichControl& control)
    {
        action.attach(control);
    }

    void RichControl::invokeActionOnClick(Action& action, const ClickEvent& event)
    {
        // Resolve the command from the same presenter that supplied its enabled state.
        action.invoke(event.form, this, event.stamp);
    }

    void RichControl::adjustText(AdjustTextEvent& event) const
    {
        // Named rather than written in: a control's own text is usually the whole answer, and
        // what a gather costs is what it copies - see AdjustTextEventBase::contribute.
        event.contribute(m_text);
        Control::adjustText(event);
    }

    void RichControl::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        event.text << m_tooltipText;
        // The base emits the event and, if nothing produced text, adds the control's own
        // text when it is trimmed.
        Control::nestedAdjustTooltip(event);
    }

    void RichControl::styleMetricsChanged()
    {
        if (m_style)
            takeStyleMetrics(styleMetrics(*m_style));
    }

    void RichControl::invalidateAfterTextChange(const InvalidationScope scope)
    {
        if (scope == InvalidationScope::Layout)
            invalidateFormAlign();
        else
            invalidate();
    }

    void RichControl::takeStyleMetrics(const ControlMetrics& resolved)
    {
        ControlMetrics metrics = resolved;
        metrics.copyFields(m_metrics, m_statedMetrics);
        m_metrics = metrics;
    }

}
