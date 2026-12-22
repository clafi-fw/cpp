module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.PictureView;

import ClaFi.Core.Foundation;

import ClaFi.Core.Graphics.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // A zoomable picture with a crosshair on the selected pixel. See Controls
    export class PictureView : public Control
    {
    public:
        // The selected pixel or picture changed. See Controls#pictureview-selectionchangeevent
        struct SelectionChangeEvent : public EventOf<PictureView>
        {
            using EventOf<PictureView>::EventOf;
        };

        // A double click on a pixel. See Controls#pictureview-pixelactivateevent
        struct PixelActivateEvent : public EventOf<PictureView>
        {
            using EventOf<PictureView>::EventOf;
        };

        // The zoom factor changed. See Controls#pictureview-zoomchangeevent
        struct ZoomChangeEvent : public EventOf<PictureView>
        {
            using EventOf<PictureView>::EventOf;
        };
    public:
        template<typename... Args>
        explicit PictureView(const CreateParams&, Args&&...);
    public:
        // Also raised by setPicture. See Controls#pictureview-selectionchangeevent
        DECLARE_EVENT(PictureView::SelectionChangeEvent, OnSelectionChange, onSelectionChange)
        // Raised on a pixel double click. See Controls#pictureview-pixelactivateevent
        DECLARE_EVENT(PictureView::PixelActivateEvent, OnPixelActivate, onPixelActivate)
        // Reports the new zoom factor. See Controls#pictureview-zoomchangeevent
        DECLARE_EVENT(PictureView::ZoomChangeEvent, OnZoomChange, onZoomChange)
    public:
        // The picture shown, borrowed for as long as it is shown. Null shows nothing. A new
        // picture opens at the fit zoom with its middle pixel selected.
        void setPicture(const Graphics::Bitmap*);
        [[nodiscard]] const Graphics::Bitmap* picture() const { return m_picture; }
        // The pixel the crosshair stands on, or none.
        [[nodiscard]] std::optional<IntPoint> selection() const;
        // A pixel outside the picture selects nothing.
        void setSelection(std::optional<IntPoint>);
        [[nodiscard]] std::optional<Color> selectedColor() const;
        // Device pixels per picture pixel: 1 draws the picture one for one.
        [[nodiscard]] float zoom() const { return m_zoom; }
        // Zooms about the crosshair position, or about the middle of the view with no selection.
        void setZoom(float);
        // A step multiplies the zoom by k_zoomStep. See Controls#pictureview
        void zoomBySteps(float steps);
        // Slider positions count zoom steps from k_minZoom. See Controls#pictureview
        [[nodiscard]] static float zoomFromSliderPosition(float position);
        [[nodiscard]] static float sliderPositionFromZoom(float zoom);
        [[nodiscard]] static float maxZoomSliderPosition();
        // The zoom that shows the whole picture in the view, never above one for one.
        [[nodiscard]] float fitZoom() const;
        static constexpr float k_minZoom = 0.05f;
        static constexpr float k_maxZoom = 50.0f;
        // The factor one notch of the wheel or one press of a button zooms by.
        static constexpr float k_zoomStep = 1.25f;
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"PictureView"; }
    protected:
        [[nodiscard]] NavigationReach navigationReach() const override { return NavigationReach::Yes; }
        [[nodiscard]] MouseFocus mouseFocus() const override { return MouseFocus::Self; }
        [[nodiscard]] ClickTarget clickTarget() const override { return ClickTarget::Self; }
        // What is on screen, so a release after a pan does not carry the view back to the pixel.
        [[nodiscard]] FloatRect scrollHotspot() const override;
        [[nodiscard]] FloatRect contextMenuAnchor() const override;
        [[nodiscard]] ScaledSize calculateContent(AlignEvent&) override;
        void paintSurface(PaintEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void doubleClick(DoubleClickEvent&) override;
        void nestedDrag(DragEvent&) override;
        void nestedMouseWheel(MouseWheelEvent&) override;
        void nestedContextPopup(ContextPopupEvent&) override;
    private:
        // What a zoom keeps still: a point of the picture, and the point in the form it stays
        // under, both taken from the origin before the placement floored it. See anchorAt
        struct Anchor
        {
            FloatPoint picturePoint{};
            PointInForm formPoint{};
        };
        // One axis of a placement. See placeAlong
        struct AxisPlacement
        {
            float origin{}; // where the picture was asked to stand, before the floor
            float pictureOffset{};
            float extent{};
            float scroll{};
        };
        // The weight of the second pixel is in 256ths. Nearest-neighbor sampling uses the
        // same index twice and a weight of zero.
        struct AxisSample
        {
            int firstPixelIndex{};
            int secondPixelIndex{};
            int secondPixelWeight{};
        };
    private:
        // The picture as drawn, in device pixels.
        [[nodiscard]] FloatSize zoomedPictureSize() const;
        // Puts the picture's top left at origin, measured from the window's top left, and
        // derives from that what the view measures and where the bars have to stand.
        void placeAt(FloatPoint origin, float minVisibleMargin = k_minVisibleMargin);
        void placeAfterResize(FloatPoint previousOrigin, FloatSize windowSize);
        // Along one axis: origin held so a margin stays in the window, where the picture then
        // starts in the view, what the view measures, and where the bar has to stand.
        [[nodiscard]] static AxisPlacement placeAlong(float origin, float size, float window,
            float margin);
        // The current scroll bar positions in device pixels.
        [[nodiscard]] FloatPoint scrollOffset() const;
        // The picture origin relative to the window, including the fractional pixel offset.
        [[nodiscard]] FloatPoint pictureOriginInWindow() const;
        // Sets the bars where a placement needs them.
        void scrollTo(FloatPoint scroll);
        [[nodiscard]] FloatPoint picturePointAt(PointInForm) const;
        [[nodiscard]] PointInForm pointInForm(FloatPoint picturePoint) const;
        [[nodiscard]] std::optional<FloatPoint> hitPicture(PointInForm) const;
        void selectAt(PointInForm);
        void setCrosshairPosition(std::optional<FloatPoint> position);
        // What a zoom about a point in the form keeps still: the point of the picture under
        // it, taken from the origin before the placement floored it.
        [[nodiscard]] Anchor anchorAt(PointInForm) const;
        [[nodiscard]] Anchor anchorAtSelection() const;
        // The form is laid out: the fit a new picture waits for, the window a placement has to
        // be measured against again, the bars a placement left to set.
        void aligned();
        void notifySelectionChange();
        void notifyPixelActivation();
        void notifyZoomChange();
        // Draws the part of the picture in visible, and answers the device pixels it drew.
        IntRect paintPicture(PaintEvent&, const FloatRect& pictureRect, const FloatRect& visible);
        // Draws the checkerboard in the visible area outside the picture.
        void paintOutsidePicture(PaintEvent&, const IntRect& shown, const IntRect& covered,
            IntPoint pictureAt);
        void paintCheckerboardStrip(PaintEvent&, const IntRect& strip, IntPoint pictureAt);
        void paintCrosshair(PaintEvent&, const FloatRect& pictureRect, const IntRect& covered);
        // Brings the cache to hold this region of the picture at the zoom, sampling only what
        // it does not hold yet. The region is in the cache's coordinates: device pixels from
        // the picture's top left.
        void renderCache(const IntRect& region);
        // Samples pixels [from, to) of one row of the cache into line. Both line and columns
        // start at column at.x of row at.y, in the cache's coordinates.
        void renderRowSegment(Color* line, const AxisSample* columns, int from, int to,
            IntPoint at) const;
        // At k_nearestNeighborZoomThreshold and above, use the nearest pixel.
        [[nodiscard]] AxisSample axisSampleAt(int cachePos, int limit) const;
        [[nodiscard]] const Color* cacheRow(int y) const;
        // The four pixels around a sample blended: tx toward b and d, ty toward c and d.
        [[nodiscard]] static Color bilinearColor(Color a, Color b, Color c, Color d,
            int tx, int ty);
        [[nodiscard]] Color pixelClamped(int x, int y) const;
        // The crosshair's pixel at a device point: the contrast of the picture or the square there.
        [[nodiscard]] Color crosshairPixelAt(IntPoint devicePoint, IntPoint pictureAt,
            const IntRect& covered) const;
        // A color turned against itself channel by channel, so a hairline of it reads on
        // whatever it crosses.
        [[nodiscard]] static Color contrasted(Color);
        // The square under a translucent pixel this far from the picture's top left pixel.
        [[nodiscard]] static Color transparencyCheckerColorAt(IntPoint offset);
        // The square the bare view shows this far from the picture's top left pixel.
        [[nodiscard]] static Color bareCheckerColorAt(IntPoint offset);
        [[nodiscard]] static bool isOddCheckerBand(int offset);
    private:
        // From this zoom up a picture pixel is drawn as the block it is.
        static constexpr float k_nearestNeighborZoomThreshold = 4.0f;
        // The crosshair's reach from the pixel it stands on, each way, in design units.
        static constexpr float k_crosshairArm = 24.0f;
        // Where a channel turns: below it the contrast is near white, from it near black.
        static constexpr ColorByte k_contrastThreshold = 120;
        static constexpr ColorByte k_contrastLight = 255;
        static constexpr ColorByte k_contrastDark = 11;
        // The squares under a translucent pixel and over the bare view, in device pixels.
        static constexpr int k_checkerSize = 8;
        static constexpr Color k_checkerLight{ 204, 204, 204 };
        static constexpr Color k_checkerDark{ 153, 153, 153 };
        // The bare view's squares, half as bright, so the picture's edge shows on a clear margin.
        static constexpr Color k_bareLight{ 102, 102, 102 };
        static constexpr Color k_bareDark{ 77, 77, 77 };
        // How far a press travels before it pans rather than clicks, in design units.
        static constexpr float k_panThreshold = 3.0f;
        // The margin of the picture kept visible when panning or zooming, in design units.
        static constexpr float k_minVisibleMargin = 48.0f;
    private:
        const Graphics::Bitmap* m_picture{ nullptr };
        float m_zoom{ 1.0f };
        // Where the picture starts in the view's own coordinates: past the strip it leaves bare
        // on the near side, at the edge where it hangs out.
        FloatPoint m_pictureOffset{};
        // The fraction of the origin the last placement floored away, carried so that a zoom or
        // a pan measured from the screen does not lose it again.
        FloatPoint m_originFraction{};
        // The picture and any space beside it included in the scroll range.
        FloatSize m_contentSize{};
        // The window size used for the last placement.
        FloatSize m_windowSize{};
        std::optional<FloatPoint> m_scrollBeforeAlign{};
        // Apply this offset after layout updates the scroll ranges.
        std::optional<FloatPoint> m_pendingScrollOffset{};
        // The part of the picture on screen, sampled at the zoom, so a paint copies rows and
        // a pan samples only the strip it uncovers.
        Graphics::Bitmap m_cache{};
        // What the cache holds: which device pixels of the picture, from its top left, and at
        // which zoom.
        IntRect m_cacheRect{};
        float m_cacheZoom{ 0.0f };
        std::optional<FloatPoint> m_crosshairPosition{};
        // Where the pressed pointer last stood, from which the next move pans.
        PointInForm m_lastDragPosition{};
        bool m_isPanning{ false };
        // A saved maximized window can be laid out at its normal size before the first paint.
        bool m_isInitialFitPending{ false };
        // Disconnect before destroying the other members. The form outlives this control.
        ScopedEventConnection m_alignmentConnection{};
    };


    //-------------------------------------------------------------------------


    // PictureView
    //
    // The constructor is the one definition that has to stay here: it is a template, so every
    // caller instantiates it from this interface. Every other body lives in PictureView.cpp.

    template<typename... Args>
    PictureView::PictureView(const CreateParams& params, Args&&... args)
        :
        Control{
            params,
            // **A picture is the size it is at its zoom**, so nothing about it is broken to the box
            // it is drawn in, and the bars carry the view across what does not fit. It is also
            // what tells the align pass that a scrolled body keeps the size it measured. It comes
            // before the caller's own arguments, so a stated one still wins - Props takes the
            // last match.
            WordWrap::No,
            std::forward<Args>(args)... }
    {
        m_alignmentConnection = params.form.onAligned(this, &PictureView::aligned);
    }
}
