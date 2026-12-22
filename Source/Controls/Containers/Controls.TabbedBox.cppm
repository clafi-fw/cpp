module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.TabbedBox;

import ClaFi.Controls.Panel;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.PageControl;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;
import ClaFi.Core.Foundation;

namespace ClaFi::Controls
{
    // Padding inside a TabbedBox tab strip. See Item-Containers#tabplacement
    export struct TabStripPadding : public CustomFloatPoint
    {
        using CustomFloatPoint::CustomFloatPoint;
    };

    // Spacing between items in a TabbedBox tab strip. See Item-Containers#tabplacement
    export struct TabStripSpacing : public CustomFloatPoint
    {
        using CustomFloatPoint::CustomFloatPoint;
    };

    // A tab strip and a page control that shows the selected tab's page.
    export class TabbedBox : public PanelBase
    {
    public:
        template<IsRichControl PageType>
        struct PageTab
        {
            PageType& page;
            Tab& tab;
        };
    public:
        template<typename... Args>
        explicit TabbedBox(const CreateParams&, Args&&...);
    public:
        // The left, top or bottom edge of the box. See Item-Containers#tabplacement
        DECLARE_PROPERTY(TabPlacement, tabPlacement, TabPlacement::Left)
        // How heavy the line the open tab draws along the strip is.
        DECLARE_PROPERTY(TabLineThickness, tabLineThickness, Thickness::Thin)
        // How the strip draws its tabs.
        DECLARE_PROPERTY(TabViewMode, tabViewMode, TabViewMode::Tab)
    public:
        TabStripBase& tabStrip() const;
        PageControl& pageControl() const { return m_pageControl; }
        [[nodiscard]] Control* currentPage() { return m_pageControl.currentItem(); }
        [[nodiscard]] const Control* currentPage() const { return m_pageControl.currentItem(); }
        template<IsRichControl PageType, typename... PageArgs, typename... TabArgs>
        PageTab<PageType> addPage(BodyProps<PageArgs...> pageProps, TabArgs&&... tabArgs);
    protected:
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void adjustChildPaint(AdjustPaintEvent&) override;
        void paintChildSurface(PaintEvent&) override;
        void paintChildren(PaintEvent&) override;
    private:
        class PageTabStrip : public TabStripBase
        {
        public:
            using TabStripBase::TabStripBase;
        public:
            Thickness pageBorder() const override;
        protected:
            RichControl* visualPage(RichControl* page) override;
        private:
            const TabbedBox& ownerBox() const;
        };
        // What the page came out as in the frame being painted. The run beside it is drawn from
        // these, and paintChildren paints the page first so they are this frame's answers.
        struct PageSurface
        {
            FloatRect bounds{};
            Color surface{};
            Color stroke{};
            Hsl hsl{};
            float strokeWidth{};
        };
        using PanelBase::createLeftBar;
        using PanelBase::createBody;
    private:
        Thickness pageBorder() const;
        // Whether the page's surface is carried across the strip's column to the tab line.
        [[nodiscard]] bool pageMeetsTabLine() const;
        // Where the open tab draws its line: the strip's content right edge, which is the origin
        // Tab::prepareGeometry measures its silhouette from.
        [[nodiscard]] float tabLineX() const;
        void paintPageRun(PaintEvent&);
        template <typename... Args>
        TabStripBase& createTabStrip(Args&&... args);
    private:
        // The run is open at both ends, so its top and bottom carry on into the page's own border
        // instead of closing a shape of their own.
        static constexpr RectSides k_runSides{ true, false, true, false };
    private:
        PageSurface m_pageSurface{};
        // Only a left strip has a scroll box. createTabStrip sets this pointer.
        ScrollBox* m_tabScrollBox{ nullptr };
        TabStripBase& m_tabStrip{ createTabStrip(
            m_tabPlacement,
            m_tabLineThickness,
            m_tabViewMode
        ) };
        PageControl& m_pageControl = createBody<PageControl>(
            Elements::Page
        );
    };


    //----------------------------------------------------------------------------


    template<IsRichControl PageType, typename... PageArgs, typename... TabArgs>
    TabbedBox::PageTab<PageType> TabbedBox::addPage(BodyProps<PageArgs...> pageProps, TabArgs&&... tabArgs)
    {
        PageType& page = std::apply([this](auto&&... args) -> PageType& {
            return m_pageControl.add<PageType>(std::forward<decltype(args)>(args)...);
        }, std::move(pageProps.data));
        return { page, m_tabStrip.addTabFor(page, std::forward<TabArgs>(tabArgs)...) };
    }

    template<typename ...Args>
    TabbedBox::TabbedBox(const CreateParams& params, Args&&... args)
        :
        PanelBase{ params, std::forward<Args>(args)..., Spacing{0.f, 0.f} },
        INIT_PROPERTY(tabPlacement),
        INIT_PROPERTY(tabLineThickness),
        INIT_PROPERTY(tabViewMode)
    {
        // Apply explicit padding and spacing after createTabStrip sets the defaults.
        m_tabStrip.setOverlayHost(*this);
        m_tabStrip.bindPages(m_pageControl);
        // Padding inside the tab strip. See Item-Containers#tabplacement
        BIND_PROPERTY_CALL(TabStripPadding, m_tabStrip.setPadding);
        // Spacing between items in the tab strip. See Item-Containers#tabplacement
        BIND_PROPERTY_CALL(TabStripSpacing, m_tabStrip.setSpacing);
    }

    void TabbedBox::alignContent(AlignEvent& alignEvent, ScaledPosition scaledPosition,
                                 ScaledSize& scaledDimensions)
    {
        PanelBase::alignContent(alignEvent, scaledPosition, scaledDimensions);
        if (m_tabViewMode == TabViewMode::ToolButton)
            return;

        // A horizontal strip closes the seam by moving its bar a border's width into the page:
        // the tab line then lands on the page's own border, and the open tab's fill covers the
        // stretch of it under the tab.
        // TODO: should it expand the visible page rect on paint instead, the way a left strip
        // does in paintPageRun?
        const float seam = alignEvent.scaledStrokeWidth(pageBorder());
        switch (m_tabPlacement)
        {
        case TabPlacement::Top:
            offsetControl(topBar(), { 0.0f, seam });
            break;
        case TabPlacement::Bottom:
            offsetControl(bottomBar(), { 0.0f, -seam });
            break;
        case TabPlacement::Left:
        case TabPlacement::Right:
            break;
        }
    }

    void TabbedBox::adjustChildPaint(AdjustPaintEvent& event)
    {
        PanelBase::adjustChildPaint(event);
        if (!pageMeetsTabLine())
            return;
        // The page's left corners are square: the tab line stands along that whole edge, and a
        // round corner would leave the two meeting at a curve neither of them draws.
        if (&event.control() == body())
        {
            event.setCornerRadius(Corner::TopLeft, 0.0f);
            event.setCornerRadius(Corner::BottomLeft, 0.0f);
        }
    }

    void TabbedBox::paintChildSurface(PaintEvent& event)
    {
        if (&event.control() == body())
        {
            m_pageSurface = {
                .bounds = event.controlBounds(),
                .surface = event.surfaceRgb().fullyOpaque(),
                .stroke = event.strokeRgb(),
                .hsl = event.surfaceHsl(),
                .strokeWidth = event.borderWidth()
            };
        }
        PanelBase::paintChildSurface(event);
    }

    // The page goes first, so the run beside it is filled with the color the page has just
    // settled on rather than with the frame before's. Nothing is covered by taking it out of
    // order: the run ends where the page begins, and the strip's box has no surface of its own.
    void TabbedBox::paintChildren(PaintEvent& event)
    {
        if (!pageMeetsTabLine())
            return PanelBase::paintChildren(event);

        event.paintChild(m_pageControl);
        // Every stage paints the children, because an overlay control is reached through them,
        // and the run belongs to the stage that draws content. See PaintEvent::overlayStage.
        if (!event.overlayStage())
            paintPageRun(event);
        // Said before the box is painted, so its bars are resolved against the run they now stand
        // on rather than against the surface this box stands on.
        m_tabScrollBox->setScrollBarSurface(m_pageSurface.hsl);
        for (ControlPtr& control : controls())
        {
            if (&*control != &m_pageControl && control->shown())
                event.paintChild(*control);
        }
    }

    Thickness TabbedBox::pageBorder() const
    {
        return m_pageControl.border();
    }

    bool TabbedBox::pageMeetsTabLine() const
    {
        return m_tabPlacement == TabPlacement::Left
            && m_tabViewMode == TabViewMode::Tab;
    }

    float TabbedBox::tabLineX() const
    {
        return m_tabStrip.boundsInForm().right - m_tabStrip.scaledPadding().x;
    }

    // The page's surface carried back across the strip's scroll bar, so the bar stands on the page
    // and the page reaches the tabs. It runs to the far side of the page's own left border: the
    // tab line is drawn on that edge, and one edge carries one border.
    void TabbedBox::paintPageRun(PaintEvent& event)
    {
        if (m_pageSurface.surface.isTransparent())
            return;

        RoundedRectangleParts run{
            .bounds = m_pageSurface.bounds,
            .radii = CornerRadii::Square(),
            .sides = RectSides::All()
        };
        run.bounds.left = tabLineX();
        run.bounds.right = m_pageSurface.bounds.left + m_pageSurface.strokeWidth;
        if (run.bounds.right <= run.bounds.left)
            return;

        Graphics::Canvas& canvas = event.canvas();
        canvas.fillPartialRoundedRectangle(run, m_pageSurface.surface);
        if (m_pageSurface.stroke.isTransparent() || !m_pageSurface.strokeWidth)
            return;
        run.sides = k_runSides;
        canvas.drawPartialRoundedRectangle(run, m_pageSurface.stroke, m_pageSurface.strokeWidth);
    }

    template <typename ... Args>
    TabStripBase& TabbedBox::createTabStrip(Args&&... args)
    {
        // Tool buttons stand a tool bar's distance in from every edge and from each other. Tabs
        // leave room for the line to extend past the first and last tab.
        const bool toolButtons = m_tabViewMode == TabViewMode::ToolButton;
        const Spacing spacing = toolButtons ? Spacing{ 4.0f } : Spacing{ 0.0f };
        switch (m_tabPlacement)
        {
        case TabPlacement::Top:
            return createTopBar<PageTabStrip>(
                toolButtons ? Padding{ 4.0f } : Padding{ 12.0f, 0.0f },
                spacing,
                HorizontalAlign::Left,
                std::forward<Args>(args)...
            );
        case TabPlacement::Bottom:
            return createBottomBar<PageTabStrip>(
                toolButtons ? Padding{ 4.0f } : Padding{ 12.0f, 0.0f },
                spacing,
                HorizontalAlign::Right,
                std::forward<Args>(args)...
            );
        case TabPlacement::Left:
        {
            // No surface of its own. Beside tabs the column its scroll bar stands in is the page's,
            // laid down by paintPageRun before this box paints, and a fill here would cover it.
            ScrollBox& scrollBox{ createLeftBar<ScrollBox>(
                    ScrollBars::Vertical,
                    toolButtons ? Padding{ 0.0f } : Padding{ 0.0f, 8.0f })
            };
            m_tabScrollBox = &scrollBox;
            return scrollBox.createBody<PageTabStrip>(
                toolButtons ? Padding{ 4.0f } : Padding{ 0.0f, 12.0f },
                spacing,
                std::forward<Args>(args)...
            );
        }
        case TabPlacement::Right:
            break;
        }
        noReach();
    }

}
