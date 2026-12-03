module ClaFi.PathArt.SceneLayer;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu_PathPainter;
import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        struct NeedsFrame {};

        // Measures vector artwork on the same pixel grid on which the CPU will rasterize it.
        class LayerBounds final : public IBackend
        {
        public:
            explicit LayerBounds(IntSize size) : m_size{ size } {}
            [[nodiscard]] IntRect artwork() const { return m_ink.roundedOut(); }
            BackendType type() const override { return BackendType::Cpu; }
            IntSize size() const override { return m_size; }
            void resize(IntSize) override;
            void setTransform(const Matrix3x2& transform) override { m_transform = transform; }
            void resetTransform() override { m_transform = {}; }
            void pushClip(const FloatRect&) override;
            void pushClip(const PixelPath&, const Matrix3x2*) override;
            void popClip() override { m_clips.pop_back(); }
            void fillRectangle(const FloatRect& rect, const Brush&) override { include(rectBounds(rect)); }
            void drawRectangle(const FloatRect& rect, const Brush&, float) override { include(rectBounds(rect)); }
            void fillRoundedRectangle(const FloatRect& rect, float, float, const Brush&) override { include(rectBounds(rect)); }
            void drawRoundedRectangle(const FloatRect& rect, float, float, const Brush&, float) override { include(rectBounds(rect)); }
            void fillPath(const PixelPath&, const Brush&, const Matrix3x2*) override;
            void drawPath(const PixelPath&, std::span<const PathDrawLayer>, const Matrix3x2*) override;
            void drawLine(FloatPoint, FloatPoint, const Brush&, float) override;
            void fillEllipse(FloatPoint, float, float, const Brush&) override;
            void drawEllipse(FloatPoint, float, float, const Brush&, float) override;
            bool fillPartialRoundedRectangle(const RoundedRectangleParts&, const Brush&) override { return false; }
            bool drawPartialRoundedRectangle(const RoundedRectangleParts&, const Brush&, float) override { return false; }
            bool castShadow(const RoundedRectangleParts&, const ShadowParams&) override { throw NeedsFrame{}; }

            // A drawing that reads or keeps pixels can depend on its destination. Give it the whole frame.
            Bitmap capturePixels(const IntRect&) const override { throw NeedsFrame{}; }
            PixelView stagingView(const FloatRect&) override { throw NeedsFrame{}; }
            void commitStagingView(const PixelView&) override { throw NeedsFrame{}; }
            void drawPixelView(const PixelView&, float) override { throw NeedsFrame{}; }
            void pushImage(int) override { throw NeedsFrame{}; }
            void popImage() override {}
            void drawImage(int, float) override { throw NeedsFrame{}; }
            void drawImagePart(int, const IntRect&, IntPoint, float) override { throw NeedsFrame{}; }
            bool hasImage(int) const override { throw NeedsFrame{}; }
            void clearImage(int) override { throw NeedsFrame{}; }
            void pushOpacity(float) override {}
            void popOpacity() override {}
            void beginPaint(void*, const IntRect*) override {}
            void endPaint(void*, const IntRect*, Bitmap*&) override {}
            void* getNativeRenderTarget() const override { return nullptr; }
            void* getNativeBrush(const Brush&) override { return nullptr; }
        private:
            void include(const FloatRect& rect) { m_ink.unionWith(FloatRect::intersection(rect, m_clips.back())); }
            [[nodiscard]] FloatRect rectBounds(const FloatRect&) const;
            [[nodiscard]] FloatRect pathBounds(const PixelPath&, const Matrix3x2&, float padding) const;
            IntSize m_size;
            Matrix3x2 m_transform{};
            FloatRect m_ink{};
            std::vector<FloatRect> m_clips{};
        };

        void LayerBounds::resize(const IntSize size)
        {
            m_size = size;
            m_ink = {};
            m_clips.assign(1, FloatRect::FromDimensions({}, size.toFloat()));
        }

        FloatRect LayerBounds::rectBounds(const FloatRect& rect) const
        {
            const FloatPoint center = m_transform.transform({ rect.centerX(), rect.centerY() });
            const FloatPoint half = rect.dimensions() * .5f;
            const float dx = std::abs(m_transform.a) * half.x + std::abs(m_transform.c) * half.y + 1;
            const float dy = std::abs(m_transform.b) * half.x + std::abs(m_transform.d) * half.y + 1;
            return { center.x - dx, center.y - dy, center.x + dx, center.y + dy };
        }

        FloatRect LayerBounds::pathBounds(const PixelPath& path, const Matrix3x2& transform, const float padding) const
        {
            Cpu::BakedPixelPath baked;
            baked.bake(path, Cpu::CurveQuality::Medium, transform.getScaleFactor());
            if (baked.isEmpty())
                return {};

            const FloatPoint first = transform.transform(baked.points().front().coord);
            FloatRect bounds{ first.x, first.y, first.x, first.y };
            for (const auto& point : baked.points())
            {
                const FloatPoint p = transform.transform(point.coord);
                bounds.left = std::min(bounds.left, p.x);
                bounds.top = std::min(bounds.top, p.y);
                bounds.right = std::max(bounds.right, p.x);
                bounds.bottom = std::max(bounds.bottom, p.y);
            }
            return bounds.inflated(padding + 1);
        }

        void LayerBounds::pushClip(const FloatRect& rect)
        {
            m_clips.push_back(FloatRect::intersection(m_clips.back(), rectBounds(rect)));
        }

        void LayerBounds::pushClip(const PixelPath& path, const Matrix3x2* transform)
        {
            const auto matrix = transform ? m_transform * *transform : m_transform;
            m_clips.push_back(FloatRect::intersection(m_clips.back(), pathBounds(path, matrix, .5f)));
        }

        void LayerBounds::fillPath(const PixelPath& path, const Brush&, const Matrix3x2* transform)
        {
            include(pathBounds(path, transform ? m_transform * *transform : m_transform, .5f));
        }

        void LayerBounds::drawPath(const PixelPath& path, const std::span<const PathDrawLayer> layers, const Matrix3x2* transform)
        {
            const auto matrix = transform ? m_transform * *transform : m_transform;
            float reach{};
            for (const PathDrawLayer& layer : layers)
            {
                if (layer.geometry.mode != PathRenderMode::Fill)
                {
                    const float width = layer.geometry.strokeWidth;
                    reach = std::max(reach, layer.geometry.mode == PathRenderMode::Stroke ? .5f * width : width);
                }
            }
            include(pathBounds(path, matrix, reach * matrix.getScaleFactor()));
        }

        void LayerBounds::drawLine(const FloatPoint from, const FloatPoint to, const Brush&, const float width)
        {
            const FloatPoint a = m_transform.transform(from);
            const FloatPoint b = m_transform.transform(to);
            const FloatRect box{ std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y) };
            include(box.inflated(width * .5f * m_transform.getScaleFactor() + 1));
        }

        void LayerBounds::fillEllipse(const FloatPoint center, const float rx, const float ry, const Brush&)
        {
            if (rx == ry)
            {
                const FloatPoint at = m_transform.transform(center);
                const float radius = rx * m_transform.getScaleFactor() + 1;
                include({ at.x - radius, at.y - radius, at.x + radius, at.y + radius });
            }
            else
                include(rectBounds({ center.x - rx, center.y - ry, center.x + rx, center.y + ry }));
        }

        void LayerBounds::drawEllipse(const FloatPoint center, const float rx, const float ry, const Brush& brush, float)
        {
            fillEllipse(center, rx, ry, brush);
        }
    }

    IntRect SceneLayer::artworkBounds(const IntSize size, const Matrix3x2& transform, const FloatRect& bounds) const
    {
        auto backend = std::make_unique<LayerBounds>(size);
        const LayerBounds& ink = *backend;
        Canvas canvas{ std::move(backend) };
        canvas.setTransform(transform);
        try
        {
            m_drawing(SceneFrame::FromBounds(canvas, bounds));
        }
        catch (const NeedsFrame&)
        {
            return IntRect::FromDimensions({}, size);
        }
        return ink.artwork();
    }
}
