module ClaFi.Controls.PictureView;

import ClaFi.Core.Foundation;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        // The whole pixels a clip leaves whole: a row or a column it cuts through belongs to
        // whatever stands past it.
        [[nodiscard]] IntRect wholePixelsInside(const FloatRect& clip)
        {
            return {
                static_cast<int>(std::ceil(clip.left)),
                static_cast<int>(std::ceil(clip.top)),
                static_cast<int>(std::floor(clip.right)),
                static_cast<int>(std::floor(clip.bottom)),
            };
        }

        // The device pixel the picture's top left lands in, where the cache and the squares start.
        [[nodiscard]] IntPoint originPixel(const FloatRect& pictureRect)
        {
            return {
                static_cast<int>(std::lround(pictureRect.left)),
                static_cast<int>(std::lround(pictureRect.top)),
            };
        }
    }

    // A new picture opens on its middle pixel, so the readout and the zoom have a pixel to stand
    // on before anything is clicked.
    void PictureView::setPicture(const Graphics::Bitmap* picture)
    {
        m_picture = picture;
        m_window = {};
        m_scrollBeforeAlign.reset();
        m_scrollWanted.reset();
        m_cache = Graphics::Bitmap{};
        m_cacheZoom = 0.0f;
        m_panning = false;
        const bool shown = picture && !picture->empty();
        if (shown)
        {
            m_selection = IntPoint{ picture->width() / 2, picture->height() / 2 };
        }
        else
        {
            m_selection.reset();
            m_pictureAt = {};
            m_originFraction = {};
            m_content = {};
        }
        m_fitUntilPaint = shown;
        invalidateFormAlign();
        announceSelection();
    }

    void PictureView::setSelection(std::optional<IntPoint> value)
    {
        if (value && m_picture)
        {
            const bool inside = value->x >= 0 && value->x < m_picture->width()
                && value->y >= 0 && value->y < m_picture->height();
            if (!inside)
                value.reset();
        }
        else
        {
            value.reset();
        }

        if (value == m_selection)
            return;

        m_selection = value;
        invalidate();
        announceSelection();
    }

    std::optional<Color> PictureView::selectedColor() const
    {
        if (!m_selection || !m_picture)
            return std::nullopt;

        return pixelClamped(m_selection->x, m_selection->y);
    }

    void PictureView::setZoom(const float value)
    {
        zoomTo(value, anchorAtSelection());
    }

    void PictureView::zoomBySteps(const int steps)
    {
        setZoom(m_zoom * std::pow(k_zoomStep, static_cast<float>(steps)));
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
        FloatRect visible = visibleRectInForm();
        if (visible.empty())
            return Control::scrollHotspot();

        visible.offset(-boundsInForm().topLeft());
        return visible;
    }

    // The pixel every command in the menu is about, so one raised from the keyboard drops at the
    // crosshair. A crosshair scrolled out of sight names a place the menu must not drop at, and
    // the view stands in for it.
    FloatRect PictureView::contextMenuAnchor() const
    {
        if (!m_selection)
            return Control::contextMenuAnchor();

        FloatRect pixel = FloatRect::FromDimensions(pointInForm(m_selection->toFloat()),
            { m_zoom, m_zoom });
        if (!pixel.intersectWith(visibleRectInForm()))
            return Control::contextMenuAnchor();

        return pixel;
    }

    ScaledSize PictureView::calculateContent(AlignEvent&)
    {
        // The scroll bars can clamp their positions when the new viewport is laid out.
        if (m_picture && !m_scrollBeforeAlign)
            m_scrollBeforeAlign = scrolledBy();

        return m_content;
    }

    void PictureView::paintSurface(PaintEvent& event)
    {
        Control::paintSurface(event);

        if (!m_picture || m_picture->empty())
            return;

        m_fitUntilPaint = false;
        const FloatRect bounds = event.controlBounds();
        const FloatRect pictureRect = FloatRect::FromDimensions(bounds.topLeft() + m_pictureAt,
            pictureSize());
        const FloatRect shown = FloatRect::intersection(event.viewport(), bounds);
        const FloatRect visible = FloatRect::intersection(shown, pictureRect);
        IntRect covered = {};
        if (!visible.empty())
            covered = paintPicture(event, pictureRect, visible);

        paintBare(event, shown.roundedOut(), covered, originPixel(pictureRect));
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

        m_dragPos = event.clickPos();
        m_panning = false;
        if (const std::optional<IntPoint> pixel = pixelAt(event.clickPos()))
            setSelection(pixel);
    }

    // The second press on a pixel asks for it to be acted on - the color editor, where this
    // viewer hangs one. A double click on the squares beside the picture names no pixel and asks
    // for nothing.
    void PictureView::doubleClick(DoubleClickEvent& event)
    {
        Control::doubleClick(event);
        if (event.propagationStopped())
            return;

        if (pixelAt(event.clickPos()))
            announceActivate();
    }

    // The picture follows the pointer by what it moved since the last move. Stopped here so
    // the box scrolling this view does not read the drag as a selection reaching past its edge.
    void PictureView::nestedDrag(DragEvent& event)
    {
        if (!m_picture || m_picture->empty())
            return;

        if (!m_panning && event.unscaledDistance() < k_panThreshold)
            return;

        m_panning = true;
        m_fitUntilPaint = false;
        event.stopPropagation();

        const PointInForm current = event.currentPos();
        const FloatPoint delta = { current.x - m_dragPos.x, current.y - m_dragPos.y };
        m_dragPos = current;
        if (delta.x != 0.0f || delta.y != 0.0f)
            placeAt(originNow() + delta);
    }

    void PictureView::mouseMove(MouseMoveEvent& event)
    {
        Control::mouseMove(event);
        m_pointerPos = event.posOnForm;
    }

    // **A notch selects the pixel under the pointer and zooms about it**, so the crosshair and the
    // readout land where the zoom is going without a click. Over the squares beside the
    // picture there is no pixel to take, and the selection stands while the zoom still keeps
    // the point under the pointer still.
    void PictureView::nestedMouseWheel(MouseWheelEvent& event)
    {
        if (!m_picture || m_picture->empty())
            return;

        event.handled = true;
        if (const std::optional<IntPoint> pixel = pixelAt(m_pointerPos))
            setSelection(pixel);

        zoomTo(m_zoom * std::pow(k_zoomStep, event.delta), anchorAt(m_pointerPos));
    }

    // **The menu is about the pixel it was raised on**: the press selects that pixel first, as a
    // left one does, so the crosshair and the commands name the same one. A menu raised from the
    // keyboard moves nothing - the pixel already selected is what it is about. The commands
    // themselves are the application's: the view holds none of its own.
    void PictureView::nestedContextPopup(ContextPopupEvent& event)
    {
        if (Input::mouse().active())
        {
            if (const std::optional<IntPoint> pixel = pixelAt(form().mouseDownPos()))
                setSelection(pixel);
        }

        Control::nestedContextPopup(event);
    }

    FloatSize PictureView::pictureSize() const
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
    // and a zoom keeps its point under the pointer across the size of the window as it does
    // everywhere else.
    void PictureView::placeAt(const FloatPoint origin, const float keepInView)
    {
        const FloatRect window = windowInForm();
        const FloatSize size = pictureSize();
        const float margin = scaler().scale(keepInView);
        const AxisPlacement x = placeAlong(origin.x, size.x, window.width(), margin);
        const AxisPlacement y = placeAlong(origin.y, size.y, window.height(), margin);
        m_pictureAt = { x.pictureAt, y.pictureAt };
        m_originFraction = { x.origin - std::floor(x.origin), y.origin - std::floor(y.origin) };
        m_window = { window.width(), window.height() };
        const FloatSize content = { x.extent, y.extent };
        const FloatPoint scroll = { x.scroll, y.scroll };
        if (content == m_content)
        {
            // The bars range over this already: the view is carried now, with no pass between.
            invalidate();
            scrollTo(scroll);
            return;
        }

        m_content = content;
        m_scrollWanted = scroll;
        invalidateFormAlign();
    }

    void PictureView::placeAfterResize(const FloatPoint previousOrigin, const FloatSize windowSize)
    {
        if (m_window.x <= 0.0f || m_window.y <= 0.0f)
        {
            placeAt(previousOrigin);
            return;
        }

        const FloatSize growth = windowSize - m_window;
        if (!m_selection)
        {
            placeAt(previousOrigin + growth * 0.5f);
            return;
        }

        const FloatPoint pixelCenter = m_selection->toFloat() + FloatPoint{ 0.5f, 0.5f };
        const FloatPoint target = previousOrigin + pixelCenter * m_zoom;
        const FloatPoint targetFraction = { target.x / m_window.x, target.y / m_window.y };
        // A visible target near an edge can leave less than the usual pan margin after a resize.
        const bool targetVisible = FloatRect::FromDimensions({}, m_window).contains(target);
        placeAt(previousOrigin + growth * targetFraction, targetVisible ? 0.0f : k_keepInView);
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

    FloatPoint PictureView::scrolledBy() const
    {
        const FloatRect window = windowInForm();
        const FloatRect bounds = boundsInForm();
        return { window.left - bounds.left, window.top - bounds.top };
    }

    FloatPoint PictureView::originNow() const
    {
        return m_pictureAt + m_originFraction - scrolledBy();
    }

    void PictureView::scrollTo(const FloatPoint scroll)
    {
        const FloatPoint delta = scroll - scrolledBy();
        if (delta.x != 0.0f || delta.y != 0.0f)
            scrollViewBy(delta);
    }

    FloatPoint PictureView::pointInControl(const PointInForm point) const
    {
        const FloatRect bounds = boundsInForm();
        return { point.x - bounds.left, point.y - bounds.top };
    }

    FloatPoint PictureView::picturePointAt(const FloatPoint pointInControl) const
    {
        return {
            (pointInControl.x - m_pictureAt.x) / m_zoom,
            (pointInControl.y - m_pictureAt.y) / m_zoom,
        };
    }

    PointInForm PictureView::pointInForm(const FloatPoint picturePoint) const
    {
        return boundsInForm().topLeft() + m_pictureAt + picturePoint * m_zoom;
    }

    std::optional<IntPoint> PictureView::pixelAt(const PointInForm point) const
    {
        if (!m_picture || m_picture->empty())
            return std::nullopt;

        const FloatPoint picturePoint = picturePointAt(pointInControl(point));
        const IntPoint pixel = {
            static_cast<int>(std::floor(picturePoint.x)),
            static_cast<int>(std::floor(picturePoint.y)),
        };
        const bool inside = pixel.x >= 0 && pixel.x < m_picture->width()
            && pixel.y >= 0 && pixel.y < m_picture->height();
        if (!inside)
            return std::nullopt;

        return pixel;
    }

    // **An anchor is taken from the origin the placement floored**, so that a zoom measured from
    // what is on screen does not lose that fraction again, and a slider dragged across its track
    // does not carry the picture off a fraction of a pixel at a time.
    PictureView::Anchor PictureView::anchorAt(const PointInForm point) const
    {
        return { picturePointAt(pointInControl(point) - m_originFraction), point };
    }

    PictureView::Anchor PictureView::anchorAtSelection() const
    {
        if (m_selection)
        {
            const FloatPoint center = m_selection->toFloat() + FloatPoint{ 0.5f, 0.5f };
            return { center, pointInForm(center) + m_originFraction };
        }

        FloatRect visible = visibleRectInForm();
        if (visible.empty())
            visible = boundsInForm();

        return anchorAt(visible.center());
    }

    void PictureView::zoomTo(const float zoom, const Anchor anchor)
    {
        const float clamped = std::clamp(zoom, k_minZoom, k_maxZoom);
        if (clamped == m_zoom)
            return;

        m_fitUntilPaint = false;
        m_zoom = clamped;
        // the top left that keeps the anchor's point of the picture under its point in the form
        const FloatPoint origin = anchor.formPoint - windowInForm().topLeft()
            - anchor.picturePoint * m_zoom;
        placeAt(origin);
        announceZoom();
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
        if (m_fitUntilPaint && windowSize != m_window)
        {
            m_scrollWanted.reset();
            const float fit = fitZoom();
            const bool changed = fit != m_zoom;
            m_zoom = fit;
            const FloatSize size = pictureSize();
            placeAt({ (window.width() - size.x) / 2.0f, (window.height() - size.y) / 2.0f });
            if (changed)
                announceZoom();
            return;
        }

        if (windowSize != m_window)
        {
            const FloatPoint scroll = m_scrollWanted ? *m_scrollWanted
                : scrollBeforeAlign.value_or(scrolledBy());
            m_scrollWanted.reset();
            placeAfterResize(m_pictureAt + m_originFraction - scroll, windowSize);
            return;
        }

        if (m_scrollWanted)
        {
            // The bars range over the new content now, and are set where the placement needs
            // them. Set, not left to glide: a bar whose range shrank under it is on its way
            // home, and setting it ends that where the placement says.
            const FloatPoint scroll = *m_scrollWanted;
            m_scrollWanted.reset();
            scrollTo(scroll);
        }
    }

    void PictureView::announceSelection()
    {
        PixelSelectEvent event{ *this };
        emitEvent(event);
    }

    void PictureView::announceActivate()
    {
        PixelActivateEvent event{ *this };
        emitEvent(event);
    }

    void PictureView::announceZoom()
    {
        ZoomChangeEvent event{ *this };
        emitEvent(event);
    }

    // **Sampled once, copied after.** The cache holds the part of the picture on screen at the
    // zoom, so a paint copies its rows into the staging view: what a paint costs is set by
    // the size of the view, and what a zoom costs is one sampling of it.
    IntRect PictureView::paintPicture(PaintEvent& event, const FloatRect& pictureRect,
        const FloatRect& visible)
    {
        const IntPoint at = originPixel(pictureRect);
        // The whole of the picture on screen, not the part this paint is asked for: a paint of
        // a corner must not shrink the cache to that corner.
        FloatRect onScreen = FloatRect::intersection(visibleRectInForm(), pictureRect);
        if (onScreen.empty())
            onScreen = visible;
        else
            onScreen.unionWith(visible);
        IntRect region = onScreen.roundedOut();
        region.offset(-at.x, -at.y);
        const FloatSize size = pictureSize();
        const IntRect extent = {
            0,
            0,
            static_cast<int>(std::ceil(size.x)),
            static_cast<int>(std::ceil(size.y)),
        };
        if (!region.intersectWith(extent))
            return {};

        const bool held = m_cacheZoom == m_zoom
            && m_cacheRect.left <= region.left && m_cacheRect.top <= region.top
            && m_cacheRect.right >= region.right && m_cacheRect.bottom >= region.bottom;
        if (!held)
            renderCache(region);

        IntRect drawn = m_cacheRect;
        drawn.offset(at);
        if (!drawn.intersectWith(visible.roundedOut()))
            return {};

        using Graphics::PixelView;
        using Graphics::Matrix3x2;
        event.canvas().stagingDraw(drawn.toFloat(), [&](PixelView view, const Matrix3x2&) {
            IntRect span = drawn;
            if (!span.intersectWith(wholePixelsInside(view.clippedBounds())))
            {
                return;
            }

            for (int y = span.top; y < span.bottom; ++y)
            {
                Color* line = view.scanLineAbs(static_cast<float>(span.left),
                    static_cast<float>(y));
                const Color* source = cacheRow(y - at.y) + (span.left - at.x - m_cacheRect.left);
                std::copy_n(source, span.width(), line);
            }
        });
        return drawn;
    }

    // **The bare part of the view shows the same squares at half the brightness**, counted from the
    // same pixel: they line up across the edge and pan with the picture, and the edge still shows.
    // The strips are staged one by one, so no pixel the picture drew is staged again.
    void PictureView::paintBare(PaintEvent& event, const IntRect& shown, const IntRect& covered,
        const IntPoint pictureAt)
    {
        if (covered.empty())
        {
            paintSquares(event, shown, pictureAt);
            return;
        }

        const IntRect strips[] = {
            { shown.left, shown.top, shown.right, covered.top },
            { shown.left, covered.top, covered.left, covered.bottom },
            { covered.right, covered.top, shown.right, covered.bottom },
            { shown.left, covered.bottom, shown.right, shown.bottom },
        };
        for (const IntRect& strip : strips)
            paintSquares(event, strip, pictureAt);
    }

    // One row of each band is built and copied down the strip, so a row costs a copy.
    void PictureView::paintSquares(PaintEvent& event, const IntRect& strip,
        const IntPoint pictureAt)
    {
        if (strip.empty())
            return;

        using Graphics::PixelView;
        using Graphics::Matrix3x2;
        event.canvas().stagingDraw(strip.toFloat(), [&](PixelView view, const Matrix3x2&) {
            IntRect span = strip;
            if (!span.intersectWith(wholePixelsInside(view.clippedBounds())))
            {
                return;
            }

            const int width = span.width();
            std::vector<Color> rows(static_cast<std::size_t>(width) * 2);
            for (int i = 0; i < width; ++i)
            {
                const int x = span.left - pictureAt.x + i;
                rows[static_cast<std::size_t>(i)] = bareSquareAt({ x, 0 });
                rows[static_cast<std::size_t>(width + i)] = bareSquareAt({ x, k_checkerSize });
            }

            for (int y = span.top; y < span.bottom; ++y)
            {
                const Color* squares = rows.data() + (inOddBand(y - pictureAt.y) ? width : 0);
                Color* line = view.scanLineAbs(static_cast<float>(span.left),
                    static_cast<float>(y));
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
        if (!m_selection)
            return;

        // the device pixel the arms cross in: the middle of the selected pixel's block
        const FloatPoint center = pictureRect.topLeft()
            + (m_selection->toFloat() + FloatPoint{ 0.5f, 0.5f }) * m_zoom;
        const IntPoint cross = {
            static_cast<int>(std::floor(center.x)),
            static_cast<int>(std::floor(center.y)),
        };
        const int arm = static_cast<int>(std::lround(event.scaleF(k_crosshairArm)));
        IntRect reach = { cross.x - arm, cross.y - arm, cross.x + arm + 1, cross.y + arm + 1 };
        if (!reach.intersectWith(event.controlBounds().roundedOut())
            || !reach.intersectWith(event.viewport().roundedOut()))
        {
            return;
        }

        const IntPoint at = originPixel(pictureRect);

        using Graphics::PixelView;
        using Graphics::Matrix3x2;
        event.canvas().stagingDraw(reach.toFloat(), [&](PixelView view, const Matrix3x2&) {
            IntRect span = reach;
            if (!span.intersectWith(wholePixelsInside(view.clippedBounds())))
            {
                return;
            }

            if (cross.y >= span.top && cross.y < span.bottom)
            {
                Color* line = view.scanLineAbs(static_cast<float>(span.left),
                    static_cast<float>(cross.y));
                for (int x = span.left; x < span.right; ++x)
                    line[x - span.left] = crosshairPixelAt({ x, cross.y }, at, covered);
            }
            if (cross.x >= span.left && cross.x < span.right)
            {
                for (int y = span.top; y < span.bottom; ++y)
                {
                    Color* pixel = view.scanLineAbs(static_cast<float>(cross.x),
                        static_cast<float>(y));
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
        std::vector<Tap> columns(static_cast<std::size_t>(width));
        for (int i = 0; i < width; ++i)
        {
            columns[static_cast<std::size_t>(i)] = tapAt(region.left + i, m_picture->width());
        }

        Graphics::Bitmap fresh{ IntSize{ width, region.height() } };
        for (int y = region.top; y < region.bottom; ++y)
        {
            const std::ptrdiff_t row = static_cast<std::ptrdiff_t>(y - region.top);
            Color* line = fresh.data() + row * fresh.stride();
            const IntPoint at = { region.left, y };
            if (kept.empty() || y < kept.top || y >= kept.bottom)
            {
                renderRun(line, columns.data(), 0, width, at);
                continue;
            }

            const Color* old = cacheRow(y) + (kept.left - m_cacheRect.left);
            std::copy_n(old, kept.width(), line + (kept.left - region.left));
            renderRun(line, columns.data(), 0, kept.left - region.left, at);
            renderRun(line, columns.data(), kept.right - region.left, width, at);
        }

        m_cache = std::move(fresh);
        m_cacheRect = region;
        m_cacheZoom = m_zoom;
    }

    void PictureView::renderRun(Color* line, const Tap* columns, const int from, const int to,
        const IntPoint at) const
    {
        const Tap row = tapAt(at.y, m_picture->height());
        const std::ptrdiff_t stride = m_picture->stride();
        const Color* first = m_picture->data() + static_cast<std::ptrdiff_t>(row.first) * stride;
        const Color* second = m_picture->data() + static_cast<std::ptrdiff_t>(row.second) * stride;
        const bool nearest = m_zoom >= k_nearestFromZoom;
        for (int i = from; i < to; ++i)
        {
            const Tap& column = columns[i];
            Color color = nearest
                ? first[column.first]
                : blendOf(first[column.first], first[column.second], second[column.first],
                    second[column.second], column.blend, row.blend);
            if (color.alpha != 255)
            {
                // **A translucent pixel is laid over squares**, and what leaves here is opaque: the
                // staging view the cache is copied into is premultiplied, and a straight color
                // at partial alpha would be added to the surface rather than blended into it.
                Color square = squareAt({ at.x + i, at.y });
                square.paintOverGeneral(color);
                color = square;
            }
            line[i] = color;
        }
    }

    PictureView::Tap PictureView::tapAt(const int cachePos, const int limit) const
    {
        const float center = (static_cast<float>(cachePos) + 0.5f) / m_zoom;
        if (m_zoom >= k_nearestFromZoom)
        {
            const int at = std::clamp(static_cast<int>(std::floor(center)), 0, limit - 1);
            return { at, at, 0 };
        }

        // between the centers of the two pixels around the sample
        const float offset = center - 0.5f;
        const int first = static_cast<int>(std::floor(offset));
        const int blend = static_cast<int>((offset - static_cast<float>(first)) * 256.0f);
        return {
            std::clamp(first, 0, limit - 1),
            std::clamp(first + 1, 0, limit - 1),
            std::clamp(blend, 0, 255),
        };
    }

    const Color* PictureView::cacheRow(const int y) const
    {
        return m_cache.data() + static_cast<std::ptrdiff_t>(y - m_cacheRect.top) * m_cache.stride();
    }

    Color PictureView::blendOf(const Color a, const Color b, const Color c, const Color d,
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
        const std::size_t stride = static_cast<std::size_t>(m_picture->stride());
        const std::size_t at = static_cast<std::size_t>(row) * stride
            + static_cast<std::size_t>(column);
        return m_picture->data()[at];
    }

    // A covered pixel is read from the cache: the picture is painted first, and brings the cache
    // to hold every pixel it draws.
    Color PictureView::crosshairPixelAt(const IntPoint devicePoint, const IntPoint pictureAt,
        const IntRect& covered) const
    {
        const IntPoint offset = devicePoint - pictureAt;
        if (!covered.contains(devicePoint))
            return contrasted(bareSquareAt(offset));

        return contrasted(cacheRow(offset.y)[offset.x - m_cacheRect.left]);
    }

    Color PictureView::contrasted(const Color pixel)
    {
        const auto channel = [](const ColorByte value) {
            return value < k_contrastThreshold ? k_contrastLight : k_contrastDark;
        };
        return { channel(pixel.red), channel(pixel.green), channel(pixel.blue) };
    }

    Color PictureView::squareAt(const IntPoint offset)
    {
        return inOddBand(offset.x) != inOddBand(offset.y) ? k_checkerDark : k_checkerLight;
    }

    Color PictureView::bareSquareAt(const IntPoint offset)
    {
        return inOddBand(offset.x) != inOddBand(offset.y) ? k_bareDark : k_bareLight;
    }

    // Counted on both sides of the picture's top left pixel, so the band just before it is odd
    // rather than a second band 0.
    bool PictureView::inOddBand(const int offset)
    {
        constexpr int k_period = k_checkerSize * 2;
        return (offset % k_period + k_period) % k_period >= k_checkerSize;
    }
}
