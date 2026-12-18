export module ClaFi.Icons.ListViews;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Icons::ListViews
{
    using namespace ::ClaFi::Graphics;

    export void drawLargeIcons(DrawIconEvent&);
    export void drawList(DrawIconEvent&);
    export void drawDetails(DrawIconEvent&);
    export void drawTiles(DrawIconEvent&);


    //-------------------------------------------------------------------------


    namespace
    {
        // The menu and the toolbar use the same eighteen-unit grid.
        class LayoutIcon
        {
        public:
            explicit LayoutIcon(DrawIconEvent& event)
                :
                ink{ event.textRgb(InkGrade::Strong) },
                accent{ event.accentRgb(InkGrade::Strongest) },
                m_canvas{ event.canvas() },
                m_box{ event.iconRect().centerRect(
                    std::min(event.iconWidth(), event.iconHeight())) }
            {
            }
        public:
            void block(float x, float y, float width, float height, Color color) const;
        public:
            const Color ink;
            const Color accent;
        private:
            Canvas& m_canvas;
            const FloatRect m_box;
        };

        void LayoutIcon::block(const float x, const float y, const float width,
            const float height, const Color color) const
        {
            const float unit = m_box.width() / 18.0f;
            const FloatRect bounds = FloatRect::FromDimensions(
                { m_box.left + x * unit, m_box.top + y * unit },
                { width * unit, height * unit });
            const float radius = std::min(height * 0.4f, 1.3f) * unit;
            m_canvas.fillRoundedRectangle(bounds, radius, radius, color);
        }
    }

    void drawLargeIcons(DrawIconEvent& event)
    {
        const LayoutIcon icon{ event };
        icon.block(1, 1, 7, 7, icon.accent);
        icon.block(10, 1, 7, 7, icon.ink);
        icon.block(1, 10, 7, 7, icon.ink);
        icon.block(10, 10, 7, 7, icon.ink);
    }

    void drawList(DrawIconEvent& event)
    {
        const LayoutIcon icon{ event };
        for (const float x : { 0.5f, 10.0f })
        {
            for (const float y : { 2.5f, 8.0f, 13.5f })
            {
                icon.block(x, y, 2, 2, icon.accent);
                icon.block(x + 3.0f, y, 4.5f, 2, icon.ink);
            }
        }
    }

    void drawDetails(DrawIconEvent& event)
    {
        const LayoutIcon icon{ event };
        icon.block(1, 2, 16, 2.5f, icon.accent);
        for (const float y : { 6.5f, 10.5f, 14.5f })
        {
            icon.block(1, y, 8, 1.5f, icon.ink);
            icon.block(11, y, 6, 1.5f, icon.ink);
        }
    }

    void drawTiles(DrawIconEvent& event)
    {
        const LayoutIcon icon{ event };
        for (const float y : { 2.0f, 10.5f })
        {
            icon.block(0.5f, y, 5.5f, 5.5f, icon.accent);
            icon.block(8, y + 0.25f, 9.5f, 1.75f, icon.ink);
            icon.block(8, y + 3.5f, 6.5f, 1.75f, icon.ink);
        }
    }
}
