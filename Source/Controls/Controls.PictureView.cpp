module ClaFi.Controls.PictureView;

import ClaFi.Core.Foundation;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        [[nodiscard]] FloatPoint pixelCenter(const IntPoint pixel)
        {
            return pixel.toFloat() + FloatPoint{ 0.5f, 0.5f };
        }

        [[nodiscard]] float zoomAfterSteps(const float zoom, const float steps)
        {
            return zoom * std::pow(PictureView::k_zoomStep, steps);
        }
    }

    // A new picture opens on its middle pixel, so the readout and the zoom have a pixel to stand
    // on before anything is clicked.
    void PictureView::setPicture(const Graphics::Bitmap* picture)
    {
        m_picture = picture;
        m_windowSize = {};
        m_scrollBeforeAlign.reset();
        m_pendingScrollOffset.reset();
        m_cache = Graphics::Bitmap{};
        m_cacheZoom = 0.0f;
        m_isPanning = false;
        const bool shown = picture && !picture->empty();
        if (shown)
        {
            m_crosshairPosition = pixelCenter(picture->size() / 2);
        }
        else
        {
            m_crosshairPosition.reset();
            m_pictureOffset = {};
            m_originFraction = {};
            m_contentSize = {};
        }
        m_isInitialFitPending = shown;
        invalidateFormAlign();
        notifySelectionChange();
    }

    std::optional<IntPoint> PictureView::selection() const
    {
        if (!m_crosshairPosition)
            return std::nullopt;

        return m_crosshairPosition->toInt();
    }

    void PictureView::setSelection(const std::optional<IntPoint> pixel)
    {
        if (pixel && m_picture && IntRect::FromSize(m_picture->size()).contains(*pixel))
        {
            setCrosshairPosition(pixelCenter(*pixel));
        }
        else
        {
            setCrosshairPosition(std::nullopt);
        }
    }

    std::optional<Color> PictureView::selectedColor() const
    {
        const std::optional<IntPoint> pixel = selection();
        if (!pixel)
            return std::nullopt;

        return pixelClamped(pixel->x, pixel->y);
    }

    void PictureView::setZoom(const float value)
    {
        const float clamped = std::clamp(value, k_minZoom, k_maxZoom);
        if (clamped == m_zoom)
            return;

        const Anchor anchor = anchorAtSelection();
        m_isInitialFitPending = false;
        m_zoom = clamped;
        const FloatPoint origin = anchor.formPoint - windowInForm().topLeft()
            - anchor.picturePoint * m_zoom;
        placeAt(origin);
        notifyZoomChange();
    }

    void PictureView::zoomBySteps(const float steps)
    {
        setZoom(zoomAfterSteps(m_zoom, steps));
    }

    float PictureView::zoomFromSliderPosition(const float position)
    {
        if (position <= 0.0f)
            return k_minZoom;
        if (position >= maxZoomSliderPosition())
            return k_maxZoom;
        return zoomAfterSteps(k_minZoom, position);
    }

    float PictureView::sliderPositionFromZoom(const float zoom)
    {
        const float bounded = std::clamp(zoom, k_minZoom, k_maxZoom);
        return std::log(bounded / k_minZoom) / std::log(k_zoomStep);
    }

    float PictureView::maxZoomSliderPosition()
    {
        return sliderPositionFromZoom(k_maxZoom);
    }

    float PictureView::fitZoom() const
    {
        if (!m_picture || m_picture->empty())
            return 1.0f;

        const FloatRect window = windowInForm();
        if (window.empty())
            return 1.0f;

        const float byWidth = window.width() / static_cast<float>(m_picture->width());
        const float byHeight = window.height() / static_cast<float>(m_picture->height());
        const float fit = std::min({ byWidth, byHeight, 1.0f });
        return std::clamp(fit, k_minZoom, k_maxZoom);
    }

    FloatRect PictureView::scrollHotspot() const
    {
        const FloatRect visible = visibleRectInControl();
        return visible.empty() ? Control::scrollHotspot() : visible;
    }

    FloatRect PictureView::contextMenuAnchor() const
    {
        if (!m_crosshairPosition)
            return Control::contextMenuAnchor();

        const PointInForm position = pointInForm(*m_crosshairPosition);
        if (!visibleRectInForm().contains(position))
            return Control::contextMenuAnchor();

        return FloatRect::FromDimensions(position, {});
    }

    ScaledSize PictureView::calculateContent(AlignEvent&)
    {
        // The scroll bars can clamp their positions when the new viewport is laid out.
        if (m_picture && !m_scrollBeforeAlign)
            m_scrollBeforeAlign = scrollOffset();

        return m_contentSize;
    }

    void PictureView::paintSurface(PaintEvent& event)
    {
        Control::paintSurface(event);

        if (!m_picture || m_picture->empty())
            return;

        m_isInitialFitPending = false;
        const FloatRect bounds = event.controlBounds();
        const FloatRect pictureRect = FloatRect::FromDimensions(bounds.topLeft() + m_pictureOffset,
            zoomedPictureSize());
        const FloatRect shown = FloatRect::intersection(event.viewport(), bounds);
        const FloatRect visible = FloatRect::intersection(shown, pictureRect);
        IntRect covered = {};
        if (!visible.empty())
            covered = paintPicture(event, pictureRect, visible);

        paintOutsidePicture(event, shown.roundedOut(), covered, pictureRect.topLeft().rounded());
        paintCrosshair(event, pictureRect, covered);
    }

    // **A press states the target**: the crosshair and the reading follow the button down rather
    // than waiting for it to come back up. A press that goes on to travel pans, and leaves selected
    // the pixel it was taken hold of at.
    void PictureView::nestedPressDown(PressDownEvent& event)
    {
        Control::nestedPressDown(event);
        if (event.propagationStopped())
            return;

        m_lastDragPosition = event.clickPos();
        m_isPanning = false;
        selectAt(event.clickPos());
    }

    // The second press on a pixel asks for it to be acted on - the color editor, where this
    // viewer hangs one. A double click on the squares beside the picture names no pixel and asks
    // for nothing.
    void PictureView::doubleClick(DoubleClickEvent& event)
    {
        Control::doubleClick(event);
        if (event.propagationStopped())
            return;

        if (hitPicture(event.clickPos()))
            notifyPixelActivation();
    }

    // The picture follows the pointer by what it moved since the last move. Stopped here so
    // the box scrolling this view does not read the drag as a selection reaching past its edge.
    void PictureView::nestedDrag(DragEvent& event)
    {
        if (!m_picture || m_picture->empty())
            return;

        if (!m_isPanning && event.unscaledDistance() < k_panThreshold)
            return;

        m_isPanning = true;
        m_isInitialFitPending = false;
        event.stopPropagation();

        const PointInForm current = event.currentPos();
        const FloatPoint delta = current - m_lastDragPosition;
        m_lastDragPosition = current;
        if (delta != FloatPoint{})
            placeAt(pictureOriginInWindow() + delta);
    }

    void PictureView::nestedMouseWheel(MouseWheelEvent& event)
    {
        if (!m_picture || m_picture->empty())
            return;

        event.handled = true;
        selectAt(event.posOnForm);

        zoomBySteps(event.delta);
    }

    // **The menu is about the pixel it was raised on**: the press selects that pixel first, as a
    // left one does, so the crosshair and the commands name the same one. A menu raised from the
    // keyboard moves nothing - the pixel already selected is what it is about. The commands
    // themselves are the application's: the view holds none of its own.
    void PictureView::nestedContextPopup(ContextPopupEvent& event)
    {
        if (event.mousePos)
            selectAt(*event.mousePos);

        Control::nestedContextPopup(event);
    }

    FloatSize PictureView::zoomedPictureSize() const
    {
        if (!m_picture)
            return {};

        const FloatSize pixels = {
            static_cast<float>(m_picture->width()),
            static_cast<float>(m_picture->height()),
        };
        return pixels * m_zoom;
    }

    // **The picture stands where it is put**, small or large, and the view is measured around it:
    // the picture, and any strip of the window it leaves bare while hanging out the other
    // side. The bars range over that, so nothing pulls the picture in to cover the window,
    // and the anchor can stay in place as the picture grows past the window.
    void PictureView::placeAt(const FloatPoint origin, const float minVisibleMargin)
    {
        const FloatRect window = windowInForm();
        const FloatSize size = zoomedPictureSize();
        const float margin = scaler().scale(minVisibleMargin);
        const AxisPlacement x = placeAlong(origin.x, size.x, window.width(), margin);
        const AxisPlacement y = placeAlong(origin.y, size.y, window.height(), margin);
        m_pictureOffset = { x.pictureOffset, y.pictureOffset };
        m_originFraction = {
            fractionalPart(x.origin),
            fractionalPart(y.origin)
        };
        m_windowSize = window.dimensions();
        const FloatSize content = { x.extent, y.extent };
        const FloatPoint scroll = { x.scroll, y.scroll };
        if (content == m_contentSize && !m_pendingScrollOffset)
        {
            // The bars range over this already: the view is carried now, with no pass between.
            invalidate();
            scrollTo(scroll);
            return;
        }

        m_contentSize = content;
        m_pendingScrollOffset = scroll;
        invalidateFormAlign();
    }

    void PictureView::placeAfterResize(const FloatPoint previousOrigin, const FloatSize windowSize)
    {
        if (m_windowSize.x <= 0.0f || m_windowSize.y <= 0.0f)
        {
            placeAt(previousOrigin);
            return;
        }

        const FloatSize growth = windowSize - m_windowSize;
        if (!m_crosshairPosition)
        {
            placeAt(previousOrigin + growth * 0.5f);
            return;
        }

        const FloatPoint target = previousOrigin + *m_crosshairPosition * m_zoom;
        const FloatPoint targetFraction = target / m_windowSize;
        // A visible target near an edge can leave less than the usual pan margin after a resize.
        const bool targetVisible = FloatRect::FromSize(m_windowSize).contains(target);
        placeAt(previousOrigin + growth * targetFraction,
            targetVisible ? 0.0f : k_minVisibleMargin);
    }

    PictureView::AxisPlacement PictureView::placeAlong(const float origin, const float size,
        const float window, const float margin)
    {
        const float keep = std::min({ margin, size, window });
        const float wanted = std::clamp(origin, keep - size, window - keep);
        const float held = std::floor(wanted);
        if (held < 0.0f)
        {
            // Hanging out the near side: measured from its edge to the far edge of the picture
            // or of the window, whichever is out further, so a strip left bare at the far side
            // is ranged over by the bar too.
            return { wanted, 0.0f, std::max(window, held + size) - held, -held };
        }

        // Inside the window, or hanging out the far side: measured as the picture, and out to
        // the far edge where it hangs out, so a picture inside the window asks for no bar and
        // a move within it asks for no pass.
        return { wanted, held, held + size > window ? held + size : size, 0.0f };
    }

    FloatPoint PictureView::scrollOffset() const
    {
        return toControl(windowInForm().topLeft());
    }

    FloatPoint PictureView::pictureOriginInWindow() const
    {
        return pointInForm({}) - windowInForm().topLeft() + m_originFraction;
    }

    void PictureView::scrollTo(const FloatPoint scroll)
    {
        const FloatPoint delta = scroll - scrollOffset();
        if (delta != FloatPoint{})
            scrollViewBy(delta);
    }

    FloatPoint PictureView::picturePointAt(const PointInForm point) const
    {
        const FloatPoint offset = point - pointInForm({});
        return offset / m_zoom;
    }

    PointInForm PictureView::pointInForm(const FloatPoint picturePoint) const
    {
        // Another wheel event can arrive before layout applies the previous notch's scroll.
        const FloatPoint viewOrigin = m_pendingScrollOffset
            ? windowInForm().topLeft() - *m_pendingScrollOffset : boundsOriginInForm();
        return viewOrigin + m_pictureOffset + picturePoint * m_zoom;
    }

    std::optional<FloatPoint> PictureView::hitPicture(const PointInForm point) const
    {
        if (!m_picture || m_picture->empty())
            return std::nullopt;

        const FloatPoint picturePoint = picturePointAt(point);
        if (!FloatRect::FromSize(m_picture->size().toFloat()).contains(picturePoint))
            return std::nullopt;

        return picturePoint;
    }

    void PictureView::selectAt(const PointInForm point)
    {
        const std::optional<FloatPoint> position = hitPicture(point);
        if (!position)
            return;

        if (m_crosshairPosition)
        {
            // Repeated notches at the same point must keep the anchor through pixel-aligned paints.
            constexpr float k_projectionTolerance = 0.001f; // device pixels
            const FloatPoint delta = anchorAtSelection().formPoint - point;
            if (std::abs(delta.x) <= k_projectionTolerance
                && std::abs(delta.y) <= k_projectionTolerance)
            {
                return;
            }
        }

        // A new hit is measured from the drawn origin. Its projection must use that origin too.
        m_originFraction = {};
        setCrosshairPosition(position);
    }

    void PictureView::setCrosshairPosition(const std::optional<FloatPoint> position)
    {
        const std::optional<IntPoint> previousPixel = selection();
        m_crosshairPosition = position;
        if (selection() != previousPixel)
        {
            invalidate();
            notifySelectionChange();
        }
    }

    // **An anchor is taken from the origin the placement floored**, so that a zoom measured from
    // what is on screen does not lose that fraction again, and a slider dragged across its track
    // does not carry the picture off a fraction of a pixel at a time.
    PictureView::Anchor PictureView::anchorAt(const PointInForm point) const
    {
        return { picturePointAt(point - m_originFraction), point };
    }

    PictureView::Anchor PictureView::anchorAtSelection() const
    {
        if (m_crosshairPosition)
            return { *m_crosshairPosition, pointInForm(*m_crosshairPosition) + m_originFraction };

        FloatRect visible = visibleRectInForm();
        if (visible.empty())
            visible = boundsInForm();

        return anchorAt(visible.center());
    }

    void PictureView::aligned()
    {
        if (!m_picture || m_picture->empty())
            return;

        const FloatRect window = windowInForm();
        if (window.empty())
            return;

        const std::optional<FloatPoint> scrollBeforeAlign =
            std::exchange(m_scrollBeforeAlign, std::nullopt);
        const FloatSize windowSize = window.dimensions();
        if (m_isInitialFitPending && windowSize != m_windowSize)
        {
            m_pendingScrollOffset.reset();
            const float fit = fitZoom();
            const bool changed = fit != m_zoom;
            m_zoom = fit;
            const FloatSize size = zoomedPictureSize();
            placeAt((windowSize - size) / 2.0f);
            if (changed)
                notifyZoomChange();
            return;
        }

        if (windowSize != m_windowSize)
        {
            const FloatPoint scroll = m_pendingScrollOffset ? *m_pendingScrollOffset
                : scrollBeforeAlign.value_or(scrollOffset());
            m_pendingScrollOffset.reset();
            placeAfterResize(m_pictureOffset + m_originFraction - scroll, windowSize);
            return;
        }

        if (m_pendingScrollOffset)
        {
            // The bars range over the new content now, and are set where the placement needs
            // them. Set, not left to glide: a bar whose range shrank under it is on its way
            // home, and setting it ends that where the placement says.
            const FloatPoint scroll = *m_pendingScrollOffset;
            m_pendingScrollOffset.reset();
            scrollTo(scroll);
        }
    }

    void PictureView::notifySelectionChange()
    {
        emitEvent<SelectionChangeEvent>(*this);
    }

    void PictureView::notifyPixelActivation()
    {
        emitEvent<PixelActivateEvent>(*this);
    }

    void PictureView::notifyZoomChange()
    {
        emitEvent<ZoomChangeEvent>(*this);
    }

    // **Sampled once, copied after.** The cache holds the part of the picture on screen at the
    // zoom, so a paint copies its rows into the staging view: what a paint costs is set by
    // the size of the view, and what a zoom costs is one sampling of it.
    IntRect PictureView::paintPicture(PaintEvent& event, const FloatRect& pictureRect,
        const FloatRect& visible)
    {
        const IntPoint at = pictureRect.topLeft().rounded();
        // The whole of the picture on screen, not the part this paint is asked for: a paint of
        // a corner must not shrink the cache to that corner.
        FloatRect onScreen = FloatRect::intersection(visibleRectInForm(), pictureRect);
        onScreen.unionWith(visible);
        IntRect region = onScreen.roundedOut();
        region.offset(-at);
        const IntRect extent = IntRect::FromSize(zoomedPictureSize().roundOut());
        if (!region.intersectWith(extent))
            return {};

        if (m_cacheZoom != m_zoom || !m_cacheRect.containsRect(region))
            renderCache(region);

        IntRect drawn = m_cacheRect;
        drawn.offset(at);
        const IntPoint cacheOrigin = drawn.topLeft();
        if (!drawn.intersectWith(visible.roundedOut()))
            return {};

        using Graphics::PixelView;
        using Graphics::Matrix3x2;
        event.canvas().stagingDraw(drawn.toFloat(), [&](PixelView view, const Matrix3x2&) {
            const IntRect clip = IntRect::intersection(drawn, view.clippedBounds().roundedIn());
            m_cache.drawRegionTo(view, IntRect::FromSize(m_cache.size()), cacheOrigin, clip);
        });
        return drawn;
    }

    // **The bare part of the view shows the same squares at half the brightness**, counted from the
    // same pixel: they line up across the edge and pan with the picture, and the edge still shows.
    // The strips are staged one by one, so no pixel the picture drew is staged again.
    void PictureView::paintOutsidePicture(PaintEvent& event, const IntRect& shown,
        const IntRect& covered, const IntPoint pictureAt)
    {
        if (covered.empty())
        {
            paintCheckerboardStrip(event, shown, pictureAt);
            return;
        }

        for (const IntRect& strip : shown.stripsAround(covered))
            paintCheckerboardStrip(event, strip, pictureAt);
    }

    // One row of each band is built and copied down the strip, so a row costs a copy.
    void PictureView::paintCheckerboardStrip(PaintEvent& event, const IntRect& strip,
        const IntPoint pictureAt)
    {
        if (strip.empty())
            return;

        using Graphics::PixelView;
        using Graphics::Matrix3x2;
        event.canvas().stagingDraw(strip.toFloat(), [&](PixelView view, const Matrix3x2&) {
            IntRect span = strip;
            if (!span.intersectWith(view.clippedBounds().roundedIn()))
            {
                return;
            }

            const int width = span.width();
            std::vector<Color> rows(static_cast<std::size_t>(width) * 2);
            for (int i = 0; i < width; ++i)
            {
                const int x = span.left - pictureAt.x + i;
                rows[static_cast<std::size_t>(i)] = bareCheckerColorAt({ x, 0 });
                rows[static_cast<std::size_t>(width + i)] =
                    bareCheckerColorAt({ x, k_checkerSize });
            }

            for (int y = span.top; y < span.bottom; ++y)
            {
                const Color* squares = rows.data()
                    + (isOddCheckerBand(y - pictureAt.y) ? width : 0);
                Color* line = view.scanLineAbs({ span.left, y });
                std::copy_n(squares, width, line);
            }
        });
    }

    // **One hairline each way through the pixel, every pixel of it the contrast of what it
    // crosses**: a picture pixel read from the cache, the square past the picture's edge.
    // See Controls#pictureview
    void PictureView::paintCrosshair(PaintEvent& event, const FloatRect& pictureRect,
        const IntRect& covered)
    {
        const std::optional<IntPoint> selectedPixel = selection();
        if (!selectedPixel)
            return;

        const FloatPoint center = pictureRect.topLeft() + pixelCenter(*selectedPixel) * m_zoom;
        const IntPoint cross = center.flooredToInt();
        const int arm = static_cast<int>(std::lround(event.scaleF(k_crosshairArm)));
        IntRect reach = { cross.x - arm, cross.y - arm, cross.x + arm + 1, cross.y + arm + 1 };
        if (!reach.intersectWith(event.controlBounds().roundedOut())
            || !reach.intersectWith(event.viewport().roundedOut()))
        {
            return;
        }

        const IntPoint at = pictureRect.topLeft().rounded();

        using Graphics::PixelView;
        using Graphics::Matrix3x2;
        event.canvas().stagingDraw(reach.toFloat(), [&](PixelView view, const Matrix3x2&) {
            IntRect span = reach;
            if (!span.intersectWith(view.clippedBounds().roundedIn()))
            {
                return;
            }

            if (cross.y >= span.top && cross.y < span.bottom)
            {
                Color* line = view.scanLineAbs({ span.left, cross.y });
                for (int x = span.left; x < span.right; ++x)
                    line[x - span.left] = crosshairPixelAt({ x, cross.y }, at, covered);
            }
            if (cross.x >= span.left && cross.x < span.right)
            {
                for (int y = span.top; y < span.bottom; ++y)
                {
                    Color* pixel = view.scanLineAbs({ cross.x, y });
                    *pixel = crosshairPixelAt({ cross.x, y }, at, covered);
                }
            }
        });
    }

    // Only what the cache does not hold yet is sampled: a pan keeps the part of the old cache
    // still on screen and samples the strip it uncovered.
    void PictureView::renderCache(const IntRect& region)
    {
        IntRect kept = region;
        if (m_cacheZoom != m_zoom || m_cache.empty() || !kept.intersectWith(m_cacheRect))
            kept = {};

        const int width = region.width();
        std::vector<AxisSample> columns(static_cast<std::size_t>(width));
        for (int i = 0; i < width; ++i)
        {
            columns[static_cast<std::size_t>(i)] =
                axisSampleAt(region.left + i, m_picture->width());
        }

        Graphics::Bitmap fresh{ region.dimensions() };
        for (int y = region.top; y < region.bottom; ++y)
        {
            Color* line = fresh.pixel(0, y - region.top);
            const IntPoint at = { region.left, y };
            if (kept.empty() || y < kept.top || y >= kept.bottom)
            {
                renderRowSegment(line, columns.data(), 0, width, at);
                continue;
            }

            const Color* old = cacheRow(y) + (kept.left - m_cacheRect.left);
            std::copy_n(old, kept.width(), line + (kept.left - region.left));
            renderRowSegment(line, columns.data(), 0, kept.left - region.left, at);
            renderRowSegment(line, columns.data(), kept.right - region.left, width, at);
        }

        m_cache = std::move(fresh);
        m_cacheRect = region;
        m_cacheZoom = m_zoom;
    }

    void PictureView::renderRowSegment(Color* line, const AxisSample* columns, const int from,
        const int to, const IntPoint at) const
    {
        const AxisSample row = axisSampleAt(at.y, m_picture->height());
        const Color* first = m_picture->pixel(0, row.firstPixelIndex);
        const Color* second = m_picture->pixel(0, row.secondPixelIndex);
        const bool nearest = m_zoom >= k_nearestNeighborZoomThreshold;
        for (int i = from; i < to; ++i)
        {
            const AxisSample& column = columns[i];
            Color color = nearest
                ? first[column.firstPixelIndex]
                : bilinearColor(first[column.firstPixelIndex], first[column.secondPixelIndex],
                    second[column.firstPixelIndex], second[column.secondPixelIndex],
                    column.secondPixelWeight, row.secondPixelWeight);
            if (!color.isFullyOpaque())
            {
                // **A translucent pixel is laid over squares**, and what leaves here is opaque: the
                // staging view the cache is copied into is premultiplied, and a straight color
                // at partial alpha would be added to the surface rather than blended into it.
                Color square = transparencyCheckerColorAt({ at.x + i, at.y });
                square.paintOverGeneral(color);
                color = square;
            }
            line[i] = color;
        }
    }

    PictureView::AxisSample PictureView::axisSampleAt(const int cachePos, const int limit) const
    {
        const float center = (static_cast<float>(cachePos) + 0.5f) / m_zoom;
        if (m_zoom >= k_nearestNeighborZoomThreshold)
        {
            const int at = std::clamp(static_cast<int>(std::floor(center)), 0, limit - 1);
            return { at, at, 0 };
        }

        // between the centers of the two pixels around the sample
        const float offset = center - 0.5f;
        const int first = static_cast<int>(std::floor(offset));
        const int blend = blendFactor256(offset - static_cast<float>(first));
        return {
            std::clamp(first, 0, limit - 1),
            std::clamp(first + 1, 0, limit - 1),
            std::min(blend, 255),
        };
    }

    const Color* PictureView::cacheRow(const int y) const
    {
        return m_cache.pixel(0, y - m_cacheRect.top);
    }

    Color PictureView::bilinearColor(const Color a, const Color b, const Color c, const Color d,
        const int tx, const int ty)
    {
        const auto mix = [](const int p, const int q, const int t) {
            return (p * (256 - t) + q * t + 128) >> 8;
        };
        const auto channel = [&](const int p, const int q, const int r, const int s) {
            return static_cast<ColorByte>(mix(mix(p, q, tx), mix(r, s, tx), ty));
        };
        return {
            channel(a.red, b.red, c.red, d.red),
            channel(a.green, b.green, c.green, d.green),
            channel(a.blue, b.blue, c.blue, d.blue),
            channel(a.alpha, b.alpha, c.alpha, d.alpha),
        };
    }

    Color PictureView::pixelClamped(const int x, const int y) const
    {
        const int column = std::clamp(x, 0, m_picture->width() - 1);
        const int row = std::clamp(y, 0, m_picture->height() - 1);
        return *m_picture->pixel(column, row);
    }

    // A covered pixel is read from the cache: the picture is painted first, and brings the cache
    // to hold every pixel it draws.
    Color PictureView::crosshairPixelAt(const IntPoint devicePoint, const IntPoint pictureAt,
        const IntRect& covered) const
    {
        const IntPoint offset = devicePoint - pictureAt;
        if (!covered.contains(devicePoint))
            return contrasted(bareCheckerColorAt(offset));

        return contrasted(cacheRow(offset.y)[offset.x - m_cacheRect.left]);
    }

    Color PictureView::contrasted(const Color pixel)
    {
        const auto channel = [](const ColorByte value) {
            return value < k_contrastThreshold ? k_contrastLight : k_contrastDark;
        };
        return { channel(pixel.red), channel(pixel.green), channel(pixel.blue) };
    }

    Color PictureView::transparencyCheckerColorAt(const IntPoint offset)
    {
        return isOddCheckerBand(offset.x) != isOddCheckerBand(offset.y)
            ? k_checkerDark : k_checkerLight;
    }

    Color PictureView::bareCheckerColorAt(const IntPoint offset)
    {
        return isOddCheckerBand(offset.x) != isOddCheckerBand(offset.y)
            ? k_bareDark : k_bareLight;
    }

    // Counted on both sides of the picture's top left pixel, so the band just before it is odd
    // rather than a second band 0.
    bool PictureView::isOddCheckerBand(const int offset)
    {
        constexpr int k_period = k_checkerSize * 2;
        return wrappedIndex(offset, k_period) >= k_checkerSize;
    }
}
