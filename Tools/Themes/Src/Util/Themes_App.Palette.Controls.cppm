export module Themes_App.Palette.Controls;

import Themes_App.Utils;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Palette;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export using OnSelectPaletteMap = std::function<void()>;

    export struct ColorHarmonyItemInitializer
    {
        ColorHarmony& harmony;
        const OnSelectPaletteMap& onSelectPaletteMap;
    };

    using ColorHarmonyItemBase = SplitButton;
    export class ColorHarmonyItem : public ColorHarmonyItemBase
    {
    public:
        template <typename... Args>
        explicit ColorHarmonyItem(const CreateParams&, Args&&...);
        ColorHarmony& harmony() const { return m_harmony; }
    protected:
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;
        void dropdown(DropdownEvent&) override;
        void drawIcon(DrawIconEvent&) override;
    private:
        class PaletteMapGrid : public StackPanel
        {
        public:
            PaletteMapGrid(const CreateParams&, const ColorHarmonyItem&);
        protected:
            void nestedClick(NestedClickEvent&) override;
            void nestedDoubleClick(NestedDoubleClickEvent& event) override { event.closeForm(); }
        private:
            const ColorHarmonyItem& m_harmonyItem;
            ColorHarmony& m_harmony{ m_harmonyItem.m_harmony };
        };
        class PaletteMapPopup : public Panel
        {
        public:
            PaletteMapPopup(const CreateParams&, const ColorHarmonyItem&);
        private:
            const ColorHarmonyItem& m_harmonyItem;
            Controls::Divider& m_separator{ createTopBar<Controls::Divider>(
                Padding{ 0.0f, 4.0f }
            ) };
            PaletteMapGrid& m_mapGrid = createBody<PaletteMapGrid>(m_harmonyItem);
        };
    private:
        void notifyPaletteMapSelected() const;
    private:
        ColorHarmony& m_harmony;
        const OnSelectPaletteMap& m_onSelectPaletteMap{};
    };


    //----------------------------------------------------------------------------


    // ColorHarmonyItem::PaletteMapGrid

    ColorHarmonyItem::PaletteMapGrid::PaletteMapGrid(const CreateParams& params,
        const ColorHarmonyItem& item)
        :
        StackPanel{
            params,
            Orientation::HorizontalWrap,
            FocusPolicy::Own,
            LaneSize{ 3 }
        },
        m_harmonyItem{ item }
    {
        for (std::size_t i = 0ull; i != m_harmony.maps().size(); ++i)
        {
            RadioButton& mapButton = add<RadioButton>(
                Tag{ i },
                Elements::ToolButton,
                ShowSelectionOnSurface::Yes,
                IconSize{ 32.0f },
                ButtonLayout::IconOnly,
                OnDrawIcon{ [this](DrawIconEvent& event) {
                    const std::size_t index = event.tag().get<std::size_t>();
                    drawPaletteMap(event, m_harmony, m_harmony.maps()[index]);
                } }
            );
            if (m_harmony.selectedMap() == &m_harmony.maps()[i])
                mapButton.makeCurrentItem();
        }
    }

    void ColorHarmonyItem::PaletteMapGrid::nestedClick(NestedClickEvent& event)
    {
        StackPanel::nestedClick(event);
        std::size_t mapIndex = event.clickedControl.tag<std::size_t>();
        m_harmony.selectMap(m_harmony.maps()[mapIndex]);
        m_harmonyItem.notifyPaletteMapSelected();
    }

    // ColorHarmonyItem
    template<typename ...Args>
    ColorHarmonyItem::ColorHarmonyItem(const CreateParams& params, Args&&... args)
        :
        ColorHarmonyItemBase{ params,
            ButtonLayout::IconOnly,
            IconSize{ 32.f, 32.0f },
            Elements::Button,
            ShowSelectionOnSurface::Yes,
            VerticalTextAnchor::Center,
            //params.theme().colors.button,
            //params.theme().metrics.listItem,
            Padding{ 0.0f },
            k_harmonyItemSize,
            std::forward<Args>(args)...
        },
        m_harmony{ Props::find<ColorHarmonyItemInitializer>(std::forward<Args>(args)...)->harmony },
        m_onSelectPaletteMap{ Props::find<ColorHarmonyItemInitializer>(std::forward<Args>(args)...)->onSelectPaletteMap }
    {
        if (selected())
            invalidateState();
    }

    void ColorHarmonyItem::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        event.placement = FormPlacement::BottomLeft;
        event.text << m_harmony.name();
    }

    void ColorHarmonyItem::nestedKeyDown(KeyDownEvent& event)
    {
        if (event.key == Keys::Return && canOpenDropdown())
        {
            event.handled = true;
            openDropdown();
            return;
        }
        ColorHarmonyItemBase::nestedKeyDown(event);
    }

    void ColorHarmonyItem::dropdown(DropdownEvent& event)
    {
        makeCurrentItem();
        event.executeDropdown<PaletteMapPopup>(*this);
    }

    void ColorHarmonyItem::drawIcon(DrawIconEvent& event)
    {
        drawPaletteMap(event, m_harmony, *m_harmony.selectedMap(), static_cast<std::size_t>(m_harmony.kind()));
    }

    ColorHarmonyItem::PaletteMapPopup::PaletteMapPopup(const CreateParams& params,
        const ColorHarmonyItem& harmonyItem)
        :
        Panel{
            params,
            TextPlacement::Top,
            Padding{ 4.0f },
            Spacing{ 4.0f },
            Elements::Menu
        },
        m_harmonyItem{ harmonyItem }
    {
        text() << ColoredText{ InkGrade::Muted, harmonyItem.harmony().name() };
    }

    void ColorHarmonyItem::notifyPaletteMapSelected() const
    {
        invalidate();
        if (m_onSelectPaletteMap)
            m_onSelectPaletteMap();
    }
}
