module ClaFi.Controls.Menu;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        constexpr float k_trailingColumnGap = 12.0f;
        constexpr float k_shortcutIconGap = 4.0f;
    }

    void Menu::openOn(Control& item)
    {
        item.makeCurrentItem(ScrollIntoView::No);
        item.scrollIntoViewOnAlign();
    }

    void Menu::markCurrent(MenuItem& item, const MenuSelection selection)
    {
        const bool indicator = selection == MenuSelection::FocusedIndicator;
        if (indicator)
            item.setIndicatorVisibility(IndicatorVisibility::Always);
        else
            item.setShowSelectionOnSurface(ShowSelectionOnSurface::Yes);
        item.bindChoiceState([]() { return true; }, {},
            indicator ? StatePropagation::Stop : StatePropagation::Continue);
        if (indicator)
            focusOnShow(item);
        else
            openOn(item);
    }

    void Menu::executeContext(Control& owner, ContextPopupEvent& event, ActionList& items,
        const std::function<void(AdjustContextPopupEvent&)>& adjust,
        const ContextMenuOptions& options)
    {
        if (event.propagationStopped())
            return;
        AdjustContextPopupEvent request{ owner, event.form, items, event.mousePos };
        adjust(request);
        if (request.propagationStopped())
        {
            if (options.propagation == ContextPropagation::StopAlways)
                event.stopPropagation();
            return;
        }
        executeContext(owner, event, items, options);
    }

    void Menu::executeContext(Control& owner, ContextPopupEvent& event, const ActionList& items,
        const ContextMenuOptions& options)
    {
        if (event.propagationStopped())
            return;
        if (options.propagation == ContextPropagation::StopAlways)
            event.stopPropagation();
        if (items.empty() && options.whenEmpty == EmptyContextMenu::Skip)
            return;
        if (options.propagation == ContextPropagation::StopOnMenu)
            event.stopPropagation();
        Menu menu{ owner };
        for (Action* command : options.commandBar)
        {
            if (command && std::ranges::find(items, command) != items.end())
                menu.addToCommandBar(*command);
        }
        menu.addActions(items);
        menu.execute();
    }

    void Menu::openSubmenu(SubmenuOpener& group)
    {
        if (activePopup() && activePopup()->popupTarget() == &group)
        {
            return;
        }
        closeActivePopup();
        if (activePopup())
        {
            return;
        }
        for (SubmenuOpener* next = &group; next;)
        {
            m_pendingSubmenuOpener = nullptr;
            if (!visible() || !next->canTakeFocus())
            {
                return;
            }
            Menu list{ *next };
            next->buildSubmenu(list);
            if (list.nothingToShow() || !next->trySetFocus())
            {
                return;
            }
            list.executeBeside(*next);
            if (list.m_commandRan)
            {
                m_commandRan = true;
                close();
                return;
            }
            next = m_pendingSubmenuOpener;
        }
    }

    void MenuItem::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        // The menu already shows the caption and shortcut.
        RichControl::nestedAdjustTooltip(event);
    }

    FloatRect MenuItem::iconRect(const PaintEvent& event) const
    {
        FloatRect bounds = MenuItemBase::iconRect(event);
        if (const ColumnMetrics* columns = leadingColumns())
        {
            const float left = event.left() + columns->maxRowPadding
                + columns->widthWithSpacing(columns->indicatorWidth)
                + (columns->iconWidth - bounds.width()) / 2.0f;
            bounds.setTopLeft({ left, bounds.top });
        }
        return bounds;
    }

    void MenuItem::adjustText(AdjustTextEvent& event) const
    {
        RichControl::adjustText(event);
    }

    void MenuItem::adjustTextRect(AdjustTextRectEvent& event) const
    {
        const float contentLeft = event.textBounds.left;
        MenuItemBase::adjustTextRect(event);
        if (const ColumnMetrics* columns = leadingColumns())
            event.textBounds.left = contentLeft + columns->captionInset(event.padding.x);
        event.textBounds.right -= trailingColumnInset(event.padding.x);
    }

    void MenuItem::paintOwnText(PaintEvent& event)
    {
        MenuItemBase::paintOwnText(event);
        if (!showsCaption() || m_trailingWidth == 0.0f)
            return;

        FloatRect content = { event.controlBounds(), -event.padding() };
        if (m_columnMetrics)
            content.right = event.right() - m_columnMetrics->maxRowPadding;
        content.left = std::max(content.left, content.right - m_trailingWidth);
        if (content.empty())
            return;

        const Graphics::ScopedCanvasClip clipScope{ event.canvas(), content };
        float iconRight = content.right;
        if (!m_shortcutText.empty())
        {
            event.controlContext().currentMatch = {};
            textEngine().drawText(
                event.controlContext(),
                content,
                m_shortcutText,
                { verticalTextAnchor(), HorizontalTextAnchor::Right },
                nullptr,
                false,
                textFormat()
            );
            iconRight -= m_shortcutSize.x + event.scale(k_shortcutIconGap);
        }
        if (const float iconSize = event.scaleF(endIconSize()); iconSize > 0.0f)
        {
            const FloatRect iconBounds = FloatRect::FromDimensions(
                { iconRight - iconSize, content.centerY() - iconSize / 2.0f },
                { iconSize, iconSize });
            DrawIconEvent iconEvent = event.iconEvent(iconBounds, tag());
            drawEndIcon(iconEvent, endIcon());
        }
    }

    DrawTextResult MenuItem::drawText(PaintEvent& event, const FloatRect& textBounds, const Text& text)
    {
        if (trailingColumnInset(event.padding().x) == 0.0f)
            return MenuItemBase::drawText(event, textBounds, text);

        // Glyph overhang also stays on the caption side of the column boundary.
        FloatRect clip = event.controlBounds();
        clip.right = textBounds.right;
        const Graphics::ScopedCanvasClip clipScope{ event.canvas(), clip };
        return MenuItemBase::drawText(event, textBounds, text);
    }

    ScaledSize MenuItem::measureText(AlignEvent& event, ScaledSize maxDimensions, const Text& text)
    {
        if (wordWrap())
        {
            const float trailingInset = trailingColumnInset(event.scaledPaddingX());
            if (const ColumnMetrics* columns = leadingColumns())
            {
                const float leadingInset = columns->captionInset(event.scaledPaddingX());
                maxDimensions.x = std::max(maxDimensions.x - leadingInset - trailingInset, 1.0f);
                return RichControl::measureText(event, maxDimensions, text);
            }
            maxDimensions.x = std::max(maxDimensions.x - trailingInset, 1.0f);
        }
        return MenuItemBase::measureText(event, maxDimensions, text);
    }

    void MenuItem::calculateChildren(FormBase& form)
    {
        if (!m_columnMetrics)
            measureTrailingContent(form.context());
        MenuItemBase::calculateChildren(form);
    }

    ScaledSize MenuItem::contentAroundText(AlignEvent& event, ScaledSize captionSize) const
    {
        ScaledSize result = MenuItemBase::contentAroundText(event, captionSize);
        if (const ColumnMetrics* columns = leadingColumns())
            result.x = captionSize.x + columns->captionInset(event.scaledPaddingX());
        if (showsCaption())
        {
            result.x += trailingColumnInset(event.scaledPaddingX());
            const float iconHeight = event.scaleF(endIconSize());
            result.y = std::max({ result.y, m_shortcutSize.y, iconHeight });
        }
        return result;
    }

    void MenuItem::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& dimensions)
    {
        if (const ColumnMetrics* columns = leadingColumns())
            position.x += columns->maxRowPadding - event.scaledPaddingX();
        MenuItemBase::alignContent(event, position, dimensions);
    }

    float MenuItem::ColumnMetrics::widthWithSpacing(float width) const
    {
        return width > 0.0f ? width + maxColumnSpacing : 0.0f;
    }

    float MenuItem::ColumnMetrics::captionInset(float rowPadding) const
    {
        return maxRowPadding - rowPadding
            + widthWithSpacing(indicatorWidth) + widthWithSpacing(iconWidth);
    }

    void MenuItem::measureTrailingContent(const FormContext& context)
    {
        m_shortcutText = {};
        m_shortcutSize = {};
        m_trailingWidth = 0.0f;
        if (!showsCaption())
            return;

        const float iconSize = context.scaleF(endIconSize());
        GetShortcutEvent event{ *this };
        emitEvent(event);
        const std::wstring shortcut = event.shortcut.text();
        if (!shortcut.empty())
        {
            m_shortcutText << ColoredText{ InkGrade::Muted, shortcut };
            m_shortcutSize = textEngine().measureText(
                context, m_shortcutText, { k_maxFloat, k_maxFloat }, false, false, textFormat());
            m_shortcutSize.x = std::ceil(m_shortcutSize.x);
        }

        m_trailingWidth = m_shortcutSize.x + iconSize;
        if (iconSize && m_shortcutSize.x)
            m_trailingWidth += context.scale(k_shortcutIconGap);
    }

    const MenuItem::ColumnMetrics* MenuItem::leadingColumns() const
    {
        return buttonLayout() == ButtonLayout::IconLeft || buttonLayout() == ButtonLayout::TextOnly
            ? m_columnMetrics
            : nullptr;
    }

    float MenuItem::trailingColumnInset(float rowPadding) const
    {
        const float width = m_columnMetrics ? m_columnMetrics->trailingWidth : m_trailingWidth;
        const float rightPadding = m_columnMetrics ? m_columnMetrics->maxRowPadding : rowPadding;
        const float gap = width > 0.0f ? formContext().scale(k_trailingColumnGap) : 0.0f;
        return width + gap + rightPadding - rowPadding;
    }

    void Menu::calculateChildren(FormBase& form)
    {
        MenuItem::ColumnMetrics columns;
        const FormContext& context = form.context();
        const float indicatorWidth = context.scale(
            context.styleMetrics(context.indices().selectionIndicator).minSize.x);
        std::vector<MenuItem*> lines;
        collectVisibleItems(body(), lines);
        for (StackPanel* column : m_itemColumns)
        {
            collectVisibleItems(*column, lines);
        }
        for (MenuItem* item : lines)
        {
            item->m_columnMetrics = &m_sharedColumnMetrics;
            item->measureTrailingContent(context);
            const ControlMetrics metrics = item->designMetrics(context);
            columns.trailingWidth = std::max(columns.trailingWidth, item->m_trailingWidth);
            columns.maxRowPadding = std::max(columns.maxRowPadding,
                context.scale(metrics.padding.x));
            if (item->leadingColumns())
            {
                columns.maxColumnSpacing = std::max(columns.maxColumnSpacing,
                    context.scale(metrics.spacing.x));
                if (item->indicatorVisibility() != IndicatorVisibility::None
                    && item->indicatorPlacement() != IndicatorPlacement::OverlayTopLeft)
                {
                    columns.indicatorWidth = indicatorWidth;
                }
                if (item->buttonLayout() == ButtonLayout::IconLeft)
                    columns.iconWidth = std::max(columns.iconWidth, context.scale(item->iconSize().x));
            }
        }
        m_sharedColumnMetrics = columns;
        BaseMenuForm::calculateChildren(form);
    }

    // **A pick that keeps the menu up changes what its lines say**, and a line reads its state
    // again only when it is told: invalidating the body reaches the controls standing directly in
    // it, which is the columns row rather than the lines inside the columns.
    void Menu::invalidateItemStates()
    {
        body().invalidateChildrenStates();
        for (StackPanel* column : m_itemColumns)
        {
            column->invalidateChildrenStates();
        }
    }

    // **A line standing in a column is a line like any other**, so the columns a menu shares reach
    // it as they reach the lines standing in the body itself: every line takes its caption's place
    // from the same metrics, read from its own leading edge.
    void Menu::collectVisibleItems(StackPanel& panel, std::vector<MenuItem*>& lines)
    {
        for (const ControlPtr& child : panel.controls())
        {
            if (!child->visible())
                continue;
            MenuItem::GetMenuItemEvent event;
            child->emitEvent(event);
            if (MenuItem* item = event.item)
            {
                lines.push_back(item);
            }
        }
    }
}
