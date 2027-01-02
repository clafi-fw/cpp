module;
#include "Windows.Headers.h"
#include <d3d11.h>
#include <d2d1effects.h>
#pragma comment(lib, "dxguid.lib")
module ClaFi.Platform.Windows.D2D;

import ClaFi.Platform.Windows.Diagnostic;
import ClaFi.Platform.Windows.Composition;
import ClaFi.Diagnostic.Options;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Windows
{
    using namespace Graphics;
    using Microsoft::WRL::ComPtr;

    [[nodiscard]] static D2D1_RECT_F nativeRect(const FloatRect& rect)
    {
        return D2D1::RectF(rect.left, rect.top, rect.right, rect.bottom);
    }

    static ComPtr<ID2D1Factory1> getD2DFactory()
    {
        static thread_local ComPtr<ID2D1Factory1> s_factory;
        if (!s_factory)
        {
            D2D1_FACTORY_OPTIONS options{};

            if constexpr (Diagnostic::Options::apiErrors() != Diagnostic::Options::ApiErrors::Ignore)
                options.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;

            HRESULT hr = D2D1CreateFactory(
                D2D1_FACTORY_TYPE_SINGLE_THREADED,
                __uuidof(ID2D1Factory1),
                &options,
                reinterpret_cast<void**>(s_factory.GetAddressOf())
            );

            if (FAILED(hr))
            {
                options.debugLevel = D2D1_DEBUG_LEVEL_NONE;
                checkHr(D2D1CreateFactory(
                    D2D1_FACTORY_TYPE_SINGLE_THREADED,
                    __uuidof(ID2D1Factory1),
                    &options,
                    reinterpret_cast<void**>(s_factory.GetAddressOf())
                ));
            }
        }
        return s_factory;
    }

    // Nests a caller's matrix inside whatever the render target is already set to: the local one
    // places the path, then the ambient one carries it to the device.
    //
    // The operand order is not interchangeable and the two matrix types will not warn about it.
    // ClaFi::Matrix3x2 and D2D1_MATRIX_3X2_F are binary compatible - deliberately so - but their
    // operator* compose in opposite orders: ClaFi's A * B applies B first, D2D's applies A
    // first. This is the D2D one, so the local matrix goes on the left.
    static D2D1_MATRIX_3X2_F nestTransform(const Matrix3x2& local, const D2D1_MATRIX_3X2_F& ambient)
    {
        return reinterpret_cast<const D2D1_MATRIX_3X2_F&>(local) * ambient;
    }


    std::size_t BrushHash::operator()(const Brush& brush) const
    {
        std::size_t hashValue = std::hash<std::size_t>{}(brush.index());

        auto combineFloat = [&hashValue](float value){
            std::uint32_t bits;
            std::memcpy(&bits, &value, sizeof(float));
            hashValue = hashValue * 31 + bits;
        };

        auto combinePoint = [&combineFloat](FloatPoint point){
            combineFloat(point.x);
            combineFloat(point.y);
        };

        auto combineColor = [&hashValue](Color color){
            hashValue = hashValue * 31 + std::hash<ColorAsUint>{}(color.asUint());
        };

        auto combineStops = [&combineFloat, &combineColor](const std::vector<GradientStop>& stops){
            for (const auto& stop : stops)
            {
                combineFloat(stop.position);
                combineColor(stop.color);
            }
        };

        std::visit([&](const auto& arg){
            using T = std::decay_t<decltype(arg)>;

            if constexpr (std::is_same_v<T, SolidColor>)
            {
                combineColor(arg.color);
            }
            else if constexpr (std::is_same_v<T, LinearGradient>)
            {
                combinePoint(arg.startPoint);
                combinePoint(arg.endPoint);
                combineStops(arg.stops);
            }
            else if constexpr (std::is_same_v<T, RadialGradient>)
            {
                combinePoint(arg.center);
                combinePoint(arg.offset);
                combineFloat(arg.radiusX);
                combineFloat(arg.radiusY);
                combineStops(arg.stops);
            }
            else if constexpr (std::is_same_v<T, PointGlow>)
            {
                combinePoint(arg.lightPos);
                combineColor(arg.lightColor);
                combineFloat(arg.lightSpread);
                combineFloat(arg.xRatio);
                hashValue = hashValue * 31 + static_cast<std::size_t>(arg.shape);
            }
        }, brush);

        return hashValue;
    }

    // --- Direct2DBackend Implementations ---

    Direct2DBackend::Direct2DBackend(IPlatformWindow& window, IntSize size)
        :
        Direct2DBackend{ size }
    {
        m_window = &window;
    }

    Direct2DBackend::Direct2DBackend(const IntSize size)
        :
        m_size{ size },
        m_clipBounds{ FloatRect::FromSize(size.toFloat()) }
    {
    }

    void Direct2DBackend::resize(IntSize size)
    {
        if (!hasArea(size))
        {
            return;
        }

        // Recorded before the target is consulted, because the size is the size whether or not
        // there is a device to hold it: this is what the target built next is built at.
        m_size = size;
        m_clipBounds = FloatRect::FromSize(size.toFloat());
        m_brushCache.clear();

        // The frame texture at the new size arrives with the next paint - see ensureTarget - and
        // the target bitmap, the images and the staging bitmap follow it there.
        m_images.clear();
    }

    FloatRect Direct2DBackend::pixelBounds(const FloatRect& rect) const
    {
        D2D1_MATRIX_3X2_F transform;
        m_renderTarget->GetTransform(&transform);
        const Matrix3x2 matrix = std::bit_cast<Matrix3x2>(transform);
        return FloatRect::FromCenter(matrix.transform(rect.center()),
            matrix.transformExtent(rect.dimensions() * .5f));
    }

    bool Direct2DBackend::isOutsideClip(const FloatRect& rect) const
    {
        return !m_clipBounds.intersects(pixelBounds(rect).inflated(1));
    }

    void Direct2DBackend::pushClip(const FloatRect& exactClipRect)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return;
        }

        m_renderTarget->PushAxisAlignedClip(nativeRect(exactClipRect), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        m_clipTypeStack.push_back({ ClipType::AxisAligned, m_clipBounds, nullptr });
        m_clipBounds.intersectWith(pixelBounds(exactClipRect).roundedOut().toFloat());
    }

    // Addition inside a clip or opacity group needs the pixels beneath it, including earlier lights.
    static void pushLayer(const ComPtr<ID2D1RenderTarget>& target, ID2D1Geometry* mask,
        const D2D1_MATRIX_3X2_F& maskTransform, const float opacity)
    {
        ComPtr<ID2D1DeviceContext> context;
        if (SUCCEEDED(target.As(&context)))
        {
            D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1();
            params.geometricMask = mask;
            params.maskTransform = maskTransform;
            params.opacity = opacity;
            params.layerOptions = D2D1_LAYER_OPTIONS1_INITIALIZE_FROM_BACKGROUND;
            if (mask)
            {
                // PushLayer saves the blend for PopLayer. Source-over would draw a translucent background twice.
                const D2D1_PRIMITIVE_BLEND previous = context->GetPrimitiveBlend();
                context->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
                context->PushLayer(&params, nullptr);
                context->SetPrimitiveBlend(previous);
                return;
            }
            context->PushLayer(&params, nullptr);
        }
        else
        {
            D2D1_LAYER_PARAMETERS params = D2D1::LayerParameters();
            params.geometricMask = mask;
            params.maskTransform = maskTransform;
            params.opacity = opacity;
            target->PushLayer(&params, nullptr);
        }
    }

    void Direct2DBackend::pushClip(const PixelPath& path, const Matrix3x2* transform)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return;
        }

        ComPtr<ID2D1PathGeometry> d2dPath = buildPathGeometry(path, true);

        const D2D1_MATRIX_3X2_F maskTransform = transform
            ? std::bit_cast<D2D1_MATRIX_3X2_F>(*transform) : D2D1::IdentityMatrix();
        pushLayer(m_renderTarget, d2dPath.Get(), maskTransform, 1);

        // Keep the PathGeometry mask alive in the scope until it is popped
        m_clipTypeStack.push_back({ ClipType::Layer, m_clipBounds, d2dPath });
        D2D1_MATRIX_3X2_F ambient;
        m_renderTarget->GetTransform(&ambient);
        const D2D1_MATRIX_3X2_F placement = transform ? nestTransform(*transform, ambient) : ambient;
        D2D1_RECT_F bounds;
        if (SUCCEEDED(d2dPath->GetBounds(&placement, &bounds)))
        {
            const FloatRect mask{ bounds.left, bounds.top, bounds.right, bounds.bottom };
            m_clipBounds.intersectWith(mask.inflated(1));
        }
    }

    void Direct2DBackend::popClip()
    {
        if (!m_isPainting || !m_renderTarget || m_clipTypeStack.empty())
        {
            return;
        }

        ClipState state = m_clipTypeStack.back();
        m_clipTypeStack.pop_back();
        m_clipBounds = state.previousClip;

        if (state.type == ClipType::AxisAligned)
        {
            m_renderTarget->PopAxisAlignedClip();
        }
        else if (state.type == ClipType::Layer)
        {
            m_renderTarget->PopLayer();
        }
    }

    void Direct2DBackend::pushOpacity(const float opacity)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return;
        }

        pushLayer(m_renderTarget, nullptr, D2D1::IdentityMatrix(), opacity);
        ++m_opacityLayers;
    }

    void Direct2DBackend::popOpacity()
    {
        if (!m_renderTarget || !m_opacityLayers)
        {
            return;
        }

        --m_opacityLayers;
        m_renderTarget->PopLayer();
    }

    // A kept image is a bitmap render target sharing the window target's device, so drawing into
    // it is a BeginDraw of its own inside the frame's - which is what a compatible target is for.
    // Redirecting m_renderTarget is the whole of it: every primitive, and the glyph renderer
    // through getNativeRenderTarget, draws through that one pointer.
    void Direct2DBackend::pushImage(int index)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return;
        }

        // The transform belongs to the **target**, and an image is a second target. It is carried
        // across so that what a caller has asked the surface for is what the image is drawn under,
        // and put back by the pop - a target keeps what it was last told between one BeginDraw and
        // the next, so an image reused on a later frame would otherwise still be carrying the
        // transform the last frame left on it.
        ImagePush push{ .previousTarget = m_renderTarget, .previousClip = m_clipBounds };
        D2D1_MATRIX_3X2_F transform;
        m_renderTarget->GetTransform(&transform);

        if (ID2D1BitmapRenderTarget* target = image(index))
        {
            push.begun = target;
            m_renderTarget = target;
            m_clipBounds = FloatRect::FromSize(m_size.toFloat());
            m_renderTarget->BeginDraw();
            m_renderTarget->SetTransform(transform);
            // ClearType, the mode the window's own target is put in, said outright rather than
            // assumed: an image is a target of its own, made at the default mode and **reused**
            // between frames.
            m_renderTarget->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        }

        m_imageStack.push_back(std::move(push));
    }

    void Direct2DBackend::popImage()
    {
        if (m_imageStack.empty())
        {
            return;
        }

        ImagePush push = m_imageStack.back();
        m_imageStack.pop_back();

        // What this EndDraw would report is that the device went while the image was being drawn,
        // and the frame's own EndDraw reports the same loss a moment later - where the whole
        // recovery already lives. Acting on it here would tear the target down inside a paint that
        // is still running.
        if (push.begun)
        {
            push.begun->EndDraw();
        }

        m_renderTarget = push.previousTarget;
        m_clipBounds = push.previousClip;
    }

    void Direct2DBackend::drawImage(int index, float opacity)
    {
        if (!m_isPainting || !m_renderTarget || !hasImage(index))
        {
            return;
        }

        ComPtr<ID2D1Bitmap> bitmap;
        if (FAILED(m_images[static_cast<std::size_t>(index)]->GetBitmap(bitmap.GetAddressOf())))
        {
            return;
        }

        // An image is a frame rather than content placed in one, so it lands on the surface's own
        // pixels whatever transform the caller is carrying, and at one to one - there is nothing
        // for an interpolation to do.
        D2D1_MATRIX_3X2_F oldTransform;
        m_renderTarget->GetTransform(&oldTransform);
        m_renderTarget->SetTransform(D2D1::IdentityMatrix());

        D2D1_SIZE_F size = bitmap->GetSize();
        m_renderTarget->DrawBitmap(
            bitmap.Get(),
            D2D1::RectF(0.0f, 0.0f, size.width, size.height),
            opacity,
            D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
        );

        m_renderTarget->SetTransform(oldTransform);
    }

    // Laid as drawImage lays a whole image: on the surface's own pixels whatever transform the
    // caller carries, and texel for texel.
    void Direct2DBackend::drawImagePart(int index, const IntRect& part, IntPoint offset,
        float opacity)
    {
        if (!m_isPainting || !m_renderTarget || !hasImage(index))
        {
            return;
        }

        ComPtr<ID2D1Bitmap> bitmap;
        if (FAILED(m_images[static_cast<std::size_t>(index)]->GetBitmap(bitmap.GetAddressOf())))
        {
            return;
        }

        const D2D1_SIZE_U size = bitmap->GetPixelSize();
        const IntRect whole = IntRect::FromSize({
            static_cast<int>(size.width),
            static_cast<int>(size.height)
        });
        IntRect owned = part;
        if (!owned.intersectWith(whole))
        {
            return;
        }

        D2D1_MATRIX_3X2_F oldTransform;
        m_renderTarget->GetTransform(&oldTransform);
        m_renderTarget->SetTransform(D2D1::IdentityMatrix());

        FloatRect bounds = owned.toFloat();
        const D2D1_RECT_F source = nativeRect(bounds);
        bounds.offset(offset.toFloat());
        const D2D1_RECT_F destination = nativeRect(bounds);
        m_renderTarget->DrawBitmap(bitmap.Get(), &destination, opacity,
            D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &source);

        m_renderTarget->SetTransform(oldTransform);
    }

    bool Direct2DBackend::hasImage(int index) const
    {
        if (!m_deviceContext || !m_targetBitmap || index < 0 || static_cast<std::size_t>(index) >= m_images.size())
        {
            return false;
        }

        const ComPtr<ID2D1BitmapRenderTarget>& stored = m_images[static_cast<std::size_t>(index)];
        if (!stored)
        {
            return false;
        }

        D2D1_SIZE_F held = stored->GetSize();
        D2D1_SIZE_F surface = m_deviceContext->GetSize();
        return held.width == surface.width && held.height == surface.height;
    }

    // A target clears only inside a draw of its own: the image being drawn into is cleared where
    // it stands, and any other is opened for the clear alone.
    void Direct2DBackend::clearImage(int index)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return;
        }

        ID2D1BitmapRenderTarget* target = image(index);
        if (!target)
        {
            return;
        }

        const D2D1_COLOR_F transparent = D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f);
        if (target == m_renderTarget.Get())
        {
            target->Clear(transparent);
            return;
        }
        target->BeginDraw();
        target->Clear(transparent);
        target->EndDraw();
    }

    bool Direct2DBackend::selectFrame(CompositionPresenter& presenter, const IntRect* dirtyRect)
    {
        if (dirtyRect && *dirtyRect != IntRect::FromSize(m_size))
        {
            return m_frame->retain();
        }
        const ComPtr<IDXGISurface> surface = presenter.beginDirectFrame();
        if (!surface)
        {
            return m_frame->retain();
        }
        const D2D1_BITMAP_PROPERTIES1 properties = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, m_targetBitmap->GetPixelFormat());
        ComPtr<ID2D1Bitmap1> target;
        if (FAILED(m_deviceContext->CreateBitmapFromDxgiSurface(surface.Get(), &properties, &target)))
        {
            return m_frame->retain();
        }
        m_retainedTarget = std::move(m_targetBitmap);
        m_targetBitmap = std::move(target);
        m_deviceContext->SetTarget(m_targetBitmap.Get());
        return true;
    }

    // **The frame's dirty rect stands as a clip** for the whole frame, as it does on the CPU
    // backend: what this pass paints is that rect, and a control reaching past it must not land
    // twice on the pixels beside it. A frame that carries alpha starts that rect from nothing.
    void Direct2DBackend::beginPaint(void* nativeContext, const IntRect* dirtyRect)
    {
        CompositionPresenter* presenter = static_cast<CompositionPresenter*>(nativeContext);
        if (!presenter || !ensureTarget(*presenter))
        {
            return;
        }
        if (!selectFrame(*presenter, dirtyRect))
        {
            discardTarget();
            return;
        }
        m_isPainting = true;
        // A frame begins on the window's own target whatever the last one left open. Drained
        // rather than dropped: an image abandoned inside its own BeginDraw refuses the next one.
        while (!m_imageStack.empty())
        {
            popImage();
        }
        m_renderTarget = m_deviceContext;
        m_renderTarget->BeginDraw();
        m_renderTarget->SetTransform(D2D1::IdentityMatrix());

        m_clipBounds = FloatRect::FromSize(m_size.toFloat());
        if (dirtyRect)
        {
            m_clipBounds.intersectWith(dirtyRect->toFloat());
            const D2D1_RECT_F clip = nativeRect(dirtyRect->toFloat());
            m_deviceContext->PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
            m_baseClip = true;
        }
        if (m_transparentBase)
        {
            m_deviceContext->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
        }
    }

    class DrawingRecorder final : public Direct2DBackend
    {
    public:
        DrawingRecorder(IntSize size, ComPtr<ID2D1Brush>& tint);
    public:
        void tintCachedDrawing(const Brush&, const Matrix3x2& brushToPixels) override;
    private:
        ComPtr<ID2D1Brush>& m_tint;
    };

    DrawingRecorder::DrawingRecorder(const IntSize size, ComPtr<ID2D1Brush>& tint)
        :
        Direct2DBackend{ size },
        m_tint{ tint }
    {
    }

    void DrawingRecorder::tintCachedDrawing(const Brush& brush, const Matrix3x2& brushToPixels)
    {
        m_tint.Attach(static_cast<ID2D1Brush*>(getNativeBrush(brush)));
        if (m_tint)
        {
            m_tint->SetTransform(reinterpret_cast<const D2D1_MATRIX_3X2_F&>(brushToPixels));
        }
    }

    static Bitmap readPixels(ID2D1DeviceContext& context, ID2D1Bitmap1& source, const IntRect& rect)
    {
        const D2D1_BITMAP_PROPERTIES1 properties = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, source.GetPixelFormat());
        ComPtr<ID2D1Bitmap1> staging;
        if (FAILED(context.CreateBitmap(D2D1::SizeU(rect.width(), rect.height()),
            nullptr, 0, &properties, staging.GetAddressOf())))
        {
            return {};
        }
        const D2D1_RECT_U area = D2D1::RectU(rect.left, rect.top, rect.right, rect.bottom);
        if (FAILED(staging->CopyFromBitmap(nullptr, &source, &area)))
        {
            return {};
        }

        Bitmap result{ rect.dimensions() };
        D2D1_MAPPED_RECT mapped{};
        if (FAILED(staging->Map(D2D1_MAP_OPTIONS_READ, &mapped)))
        {
            return {};
        }
        copyPixelRowsFromBytes(mapped.bits, mapped.pitch, result.data(), result.stride(),
            result.size());
        staging->Unmap();
        return result;
    }

    IBackend::CachedDrawing Direct2DBackend::cacheDrawing(const IntSize size, const DrawToTarget& draw)
    {
        if (!m_isPainting || !m_d2dDevice || !hasArea(size))
        {
            return {};
        }
        ComPtr<ID2D1DeviceContext> context;
        ComPtr<ID2D1CommandList> commands;
        if (FAILED(m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, context.GetAddressOf()))
            || FAILED(context->CreateCommandList(commands.GetAddressOf())))
        {
            return {};
        }
        // A separate context records the whole drawing even when the window has a small dirty clip.
        ComPtr<ID2D1Brush> tint;
        auto recorder = std::make_unique<DrawingRecorder>(size, tint);
        recorder->m_d2dDevice = m_d2dDevice;
        recorder->m_deviceContext = context;
        recorder->m_renderTarget = context;
        recorder->m_isPainting = true;
        context->SetTarget(commands.Get());
        context->BeginDraw();
        draw(std::move(recorder));
        if (FAILED(context->EndDraw()) || FAILED(commands->Close()))
        {
            return {};
        }

        D2D1_RECT_F ink{};
        if (FAILED(context->GetImageLocalBounds(commands.Get(), &ink)))
        {
            return {};
        }
        // Include the antialiasing fringe around the ink, within the requested pixel dimensions.
        const FloatRect extent = FloatRect::FromSize(size.toFloat());
        const FloatRect content = { ink.left, ink.top, ink.right, ink.bottom };
        const FloatRect clipped = FloatRect::intersection(content.inflated(1), extent);
        if (content.empty() || clipped.empty())
        {
            return [](IBackend&, const Matrix3x2&) {
                return true;
            };
        }
        const IntRect area = clipped.roundedOut();
        // Measure the artwork before recording the tint so transparent margins stay outside the cache.
        ComPtr<ID2D1CommandList> overlay;
        if (tint)
        {
            if (FAILED(context->CreateCommandList(overlay.GetAddressOf())))
            {
                return {};
            }
            context->SetTarget(overlay.Get());
            context->SetTransform(D2D1::IdentityMatrix());
            context->BeginDraw();
            context->FillRectangle(nativeRect(area.toFloat()), tint.Get());
            if (FAILED(context->EndDraw()) || FAILED(overlay->Close()))
            {
                return {};
            }
        }
        ComPtr<ID2D1Bitmap1> bitmap;
        const D2D1_BITMAP_PROPERTIES1 properties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        if (FAILED(context->CreateBitmap(D2D1::SizeU(area.width(), area.height()), nullptr, 0,
            &properties, bitmap.GetAddressOf())))
        {
            return {};
        }
        const FloatPoint origin = area.topLeft().toFloat();
        context->SetTarget(bitmap.Get());
        context->SetTransform(D2D1::Matrix3x2F::Translation(-origin.x, -origin.y));
        context->BeginDraw();
        context->Clear(D2D1::ColorF(0, 0.0f));
        context->DrawImage(commands.Get());
        if (overlay)
        {
            context->DrawImage(overlay.Get(), nullptr, nullptr, D2D1_INTERPOLATION_MODE_LINEAR,
                D2D1_COMPOSITE_MODE_SOURCE_ATOP);
        }
        if (FAILED(context->EndDraw()))
        {
            return {};
        }
        context->SetTarget(nullptr);
        // A worker has its own single-threaded factory and device. Only pixels cross to the window.
        std::shared_ptr<Bitmap> pixels;
        ComPtr<ID2D1Device> device = m_d2dDevice;
        if (m_hasPortableCache)
        {
            pixels = std::make_shared<Bitmap>(readPixels(*context.Get(), *bitmap.Get(),
                IntRect::FromSize(area.dimensions())));
            if (pixels->empty())
            {
                return {};
            }
            bitmap.Reset();
            device.Reset();
        }
        return [bitmap, device, origin, pixels](IBackend& destination, const Matrix3x2& pixelsToCanvas) mutable {
            if (destination.type() != BackendType::Direct2D)
            {
                return false;
            }
            auto* target = static_cast<ID2D1RenderTarget*>(destination.getNativeRenderTarget());
            ComPtr<ID2D1DeviceContext> targetContext;
            if (!target || FAILED(target->QueryInterface(IID_PPV_ARGS(targetContext.GetAddressOf()))))
            {
                return false;
            }
            ComPtr<ID2D1Device> targetDevice;
            targetContext->GetDevice(targetDevice.GetAddressOf());
            if (pixels)
            {
                const D2D1_BITMAP_PROPERTIES1 format = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
                if (FAILED(targetContext->CreateBitmap(D2D1::SizeU(pixels->width(), pixels->height()),
                    pixels->data(), static_cast<UINT32>(pixels->stride() * sizeof(Color)), &format,
                    bitmap.GetAddressOf())))
                {
                    return false;
                }
                device = targetDevice;
                pixels.reset();
            }
            if (targetDevice.Get() != device.Get())
            {
                return false;
            }
            D2D1_MATRIX_3X2_F transform;
            target->GetTransform(&transform);
            target->SetTransform(nestTransform(pixelsToCanvas * Matrix3x2::Translation(origin), transform));
            target->DrawBitmap(bitmap.Get(), nullptr, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            target->SetTransform(transform);
            return true;
        };
    }

    IBackend::CacheBuilderFactory Direct2DBackend::cacheBuilderFactory() const
    {
        ComPtr<IDXGISurface> surface;
        ComPtr<IDXGIDevice> device;
        ComPtr<IDXGIAdapter> adapter;
        if (!m_targetBitmap || FAILED(m_targetBitmap->GetSurface(surface.GetAddressOf()))
            || FAILED(surface->GetDevice(IID_PPV_ARGS(device.GetAddressOf())))
            || FAILED(device->GetAdapter(adapter.GetAddressOf())))
        {
            return {};
        }
        return [adapter, size = m_size]() -> std::unique_ptr<IBackend> {
            ComPtr<ID3D11Device> graphics;
            ComPtr<IDXGIDevice> dxgi;
            if (FAILED(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                graphics.GetAddressOf(), nullptr, nullptr)) || FAILED(graphics.As(&dxgi)))
            {
                return {};
            }
            auto builder = std::unique_ptr<Direct2DBackend>{ new Direct2DBackend{ size } };
            if (FAILED(getD2DFactory()->CreateDevice(dxgi.Get(), builder->m_d2dDevice.GetAddressOf())))
            {
                return {};
            }
            builder->m_hasPortableCache = true;
            builder->m_isPainting = true;
            return builder;
        };
    }

    Bitmap Direct2DBackend::capturePixels(const IntRect& rect) const
    {
        if (!m_targetBitmap || m_isPainting || rect.empty() || (m_frame && !m_frame->retain()))
        {
            return {};
        }
        const D2D1_SIZE_U size = m_targetBitmap->GetPixelSize();
        const auto surface = Rect<std::int64_t>::FromSize({ size.width, size.height });
        if (!surface.containsRect({ rect.left, rect.top, rect.right, rect.bottom }))
        {
            return {};
        }

        return readPixels(*m_deviceContext.Get(), *m_targetBitmap.Get(), rect);
    }

    void Direct2DBackend::endPaint(void* /* nativeContext */, const IntRect* /* dirtyRect */, Bitmap*&)
    {
        if (!m_deviceContext || !m_isPainting)
        {
            return;
        }

        // The frame's EndDraw is the window target's, so an image left open by an unbalanced push
        // is closed here rather than being ended in its place.
        while (!m_imageStack.empty())
        {
            popImage();
        }


        if (m_baseClip)
        {
            m_deviceContext->PopAxisAlignedClip();
            m_baseClip = false;
        }
        HRESULT hr = m_renderTarget->EndDraw();
        if (m_retainedTarget)
        {
            // ResizeBuffers requires all references to the back buffer to be released.
            m_targetBitmap = std::move(m_retainedTarget);
            m_deviceContext->SetTarget(m_targetBitmap.Get());
        }

        m_isPainting = false;
        m_clipTypeStack.clear();
        m_opacityLayers = 0;

        // Reuse the gradients that recur across frames. An animation with moving gradient
        // endpoints can produce a new brush on every paint, so bound what a frame leaves behind.
        constexpr std::size_t k_retainedBrushLimit{ 256 };
        if (m_brushCache.size() > k_retainedBrushLimit)
        {
            m_brushCache.clear();
        }

        // The device under this target is gone. The frame just drawn was discarded whole by
        // EndDraw, so there is nothing here to salvage - drop what the device owned and let the
        // next frame build a target again. Not an error to report: it is the one HRESULT this
        // backend is expected to answer rather than fail on.
        if (hr == D2DERR_RECREATE_TARGET)
        {
            discardTarget();
            return;
        }

        checkHr(hr); // Execute the check after cleanup state to prevent deadlock bugs
    }

    void* Direct2DBackend::getNativeBrush(const Brush& brush)
    {
        ID2D1Brush* rawBrush = getNativeBrushInternal(brush);
        if (!rawBrush)
        {
            return nullptr;
        }

        rawBrush->AddRef();
        return rawBrush;
    }


    void Direct2DBackend::setTransform(const Matrix3x2& matrix)
    {
        if (!m_renderTarget)
        {
            return;
        }

        m_renderTarget->SetTransform(reinterpret_cast<const D2D1_MATRIX_3X2_F&>(matrix));
    }

    void Direct2DBackend::resetTransform()
    {
        if (!m_renderTarget)
        {
            return;
        }

        m_renderTarget->SetTransform(D2D1::IdentityMatrix());
    }

    void Direct2DBackend::commitStagingView(const PixelView& view)
    {
        if (!m_renderTarget)
        {
            return;
        }

        D2D1_MATRIX_3X2_F oldTransform;
        m_renderTarget->GetTransform(&oldTransform);
        m_renderTarget->SetTransform(D2D1::IdentityMatrix());

        drawPixelView(view, 1.0f);

        m_renderTarget->SetTransform(oldTransform);
    }

    template<typename Draw>
    static void drawWithBlend(const ComPtr<ID2D1RenderTarget>& target, const BlendMode blendMode, Draw draw)
    {
        if (blendMode == BlendMode::SourceOver)
        {
            draw();
            return;
        }

        // A kept image has its own context, distinct from the one presenting the window.
        ComPtr<ID2D1DeviceContext> context;
        if (FAILED(target.As(&context)))
        {
            draw();
            return;
        }
        const D2D1_PRIMITIVE_BLEND previous = context->GetPrimitiveBlend();
        context->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_ADD);
        draw();
        context->SetPrimitiveBlend(previous);
    }

    void Direct2DBackend::drawPixelView(const PixelView& view, const float opacity, const BlendMode blendMode)
    {
        if (m_isPainting && m_renderTarget && !m_targetBitmap)
        {
            // A command list keeps a reference to each bitmap. Give each upload its own pixels until replay.
            IntRect area = view.clippedPixels();
            if (!area.intersectWith(IntRect::FromSize(m_size)))
            {
                return;
            }
            const D2D1_BITMAP_PROPERTIES properties = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            const UINT32 pitch = static_cast<UINT32>(view.stride() * sizeof(Color));
            ComPtr<ID2D1Bitmap> bitmap;
            if (SUCCEEDED(m_renderTarget->CreateBitmap(D2D1::SizeU(area.width(), area.height()),
                view.scanLineAbs(area.topLeft()), pitch, &properties, bitmap.GetAddressOf())))
            {
                const D2D1_RECT_F destination = nativeRect(area.toFloat());
                drawWithBlend(m_renderTarget, blendMode, [&] {
                    m_renderTarget->DrawBitmap(bitmap.Get(), &destination, opacity);
                });
            }
            return;
        }
        const IntRect area = uploadPixels(view);
        if (!area.empty())
        {
            drawWithBlend(m_renderTarget, blendMode, [&] {
                drawUploadedPixels(area, opacity);
            });
        }
    }

    void Direct2DBackend::drawPixelViews(const std::span<const PixelView> views, const float opacity)
    {
        if (!m_renderTarget || views.empty())
        {
            return;
        }
        D2D1::Matrix3x2F transform;
        m_renderTarget->GetTransform(&transform);
        if (!m_targetBitmap || views.size() == 1 || !transform.IsIdentity())
        {
            IBackend::drawPixelViews(views, opacity);
            return;
        }
        int previousBottom = std::numeric_limits<int>::min();
        for (const PixelView& view : views)
        {
            const IntRect area = view.clippedPixels();
            if (area.top < previousBottom)
            {
                IBackend::drawPixelViews(views, opacity);
                return;
            }
            previousBottom = area.bottom;
        }

        // Disjoint rows can share the upload bitmap through every draw in the batch.
        std::vector<IntRect> uploaded;
        uploaded.reserve(views.size());
        for (const PixelView& view : views)
        {
            const IntRect area = uploadPixels(view);
            if (!area.empty())
            {
                uploaded.push_back(area);
            }
        }
        for (const IntRect& area : uploaded)
        {
            drawUploadedPixels(area, opacity);
        }
    }

    IntRect Direct2DBackend::uploadPixels(const PixelView& view)
    {
        if (!m_isPainting || !m_renderTarget || !m_d2dBitmap || view.clippedBounds().empty())
        {
            return {};
        }
        const D2D1_SIZE_F targetSize = m_renderTarget->GetSize();
        IntRect area = view.clippedPixels();
        const IntRect target = IntRect::FromSize({
            static_cast<int>(targetSize.width),
            static_cast<int>(targetSize.height)
        });
        if (!area.intersectWith(target))
        {
            return {};
        }
        if (m_retainedTarget)
        {
            m_frame->submitBeforeUpload();
        }
        const D2D1_RECT_U destination = D2D1::RectU(area.left, area.top, area.right, area.bottom);
        const UINT32 pitch = static_cast<UINT32>(view.stride() * sizeof(Color));
        const Color* pixels = view.scanLineAbs(area.topLeft());
        return SUCCEEDED(m_d2dBitmap->CopyFromMemory(&destination, pixels, pitch)) ? area : IntRect{};
    }

    void Direct2DBackend::drawUploadedPixels(const IntRect& area, const float opacity)
    {
        // Both rectangles are the integer region just uploaded. These pixels were rasterized at
        // device pixel positions and copied to exactly those texels, so this is a texel for texel
        // blit with nothing to interpolate.
        //
        // Passing the fractional bounds for both - which is what this did - keeps the 1:1 mapping
        // but puts the sampling window half a texel off the grid. m_d2dBitmap is shared and holds
        // whatever earlier elements uploaded into it, so the filter then reaches past the upload
        // and blends in a neighbor belonging to something else: a stray fringe that appears and
        // disappears with whatever happened to be staged nearby.
        //
        // Scaling a caller asks for still happens, through the render target transform.
        const D2D1_RECT_F blitRect = nativeRect(area.toFloat());
        m_renderTarget->DrawBitmap(
            m_d2dBitmap.Get(), &blitRect, opacity,
            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &blitRect
        );
    }

    void Direct2DBackend::drawLine(FloatPoint pt1, FloatPoint pt2, const Brush& brush, float strokeWidth)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(FloatRect::FromCorners(pt1.componentMin(pt2),
                pt1.componentMax(pt2)).inflated(strokeWidth * .5f)))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        // Round, a stroke layer's default cap, which the CPU backend draws a line with.
        m_renderTarget->DrawLine(reinterpret_cast<D2D_POINT_2F&>(pt1), reinterpret_cast<D2D_POINT_2F&>(pt2), d2dBrush,
            strokeWidth, strokeStyle(StrokeCap::Round, StrokeJoin::Miter));
    }

    void Direct2DBackend::drawRectangle(const FloatRect& rect, const Brush& brush, float strokeWidth)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(rect.inflated(strokeWidth * .5f)))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        // Direct2D strokes centered on the geometry, so the rect handed to it is the centerline
        // of a stroke whose outer edge has to land on the bounds we were given.
        const FloatRect centerline = rect.inflated(-strokeWidth * 0.5f);
        m_renderTarget->DrawRectangle(nativeRect(centerline), d2dBrush, strokeWidth);
    }

    void Direct2DBackend::fillRectangle(const FloatRect& rect, const Brush& brush, const BlendMode blendMode)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(rect))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        drawWithBlend(m_renderTarget, blendMode, [&] {
            m_renderTarget->FillRectangle(nativeRect(rect), d2dBrush);
        });
    }

    void Direct2DBackend::drawRoundedRectangle(const FloatRect& rect, float radiusX, float radiusY, const Brush& brush, float strokeWidth)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(rect.inflated(strokeWidth * .5f)))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        // As drawRectangle: the centerline sits half a stroke inside the bounds, and its radii
        // shrink by the same amount so the outer corner keeps the radius that was asked for.
        const FloatRect centerline = rect.inflated(-strokeWidth * 0.5f);
        float centerRadiusX = (std::max)(0.0f, radiusX - strokeWidth * 0.5f);
        float centerRadiusY = (std::max)(0.0f, radiusY - strokeWidth * 0.5f);
        m_renderTarget->DrawRoundedRectangle(
            D2D1::RoundedRect(nativeRect(centerline), centerRadiusX, centerRadiusY), d2dBrush, strokeWidth);
    }

    void Direct2DBackend::fillRoundedRectangle(const FloatRect& rect, float radiusX, float radiusY, const Brush& brush)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(rect))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        m_renderTarget->FillRoundedRectangle(D2D1::RoundedRect(nativeRect(rect), radiusX, radiusY), d2dBrush);
    }

    bool Direct2DBackend::fillPartialRoundedRectangle(const RoundedRectangleParts&, const Brush&)
    {
        return false;
    }

    bool Direct2DBackend::drawPartialRoundedRectangle(const RoundedRectangleParts&, const Brush&, float)
    {
        return false;
    }

    void Direct2DBackend::drawEllipse(FloatPoint center, float radiusX, float radiusY, const Brush& brush, float strokeWidth)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(FloatRect::FromCenter(center, { radiusX, radiusY }).inflated(strokeWidth * .5f)))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        // As drawRectangle: the stroke lies inside the ellipse it was given.
        float centerRadiusX = (std::max)(0.0f, radiusX - strokeWidth * 0.5f);
        float centerRadiusY = (std::max)(0.0f, radiusY - strokeWidth * 0.5f);
        m_renderTarget->DrawEllipse(D2D1::Ellipse(reinterpret_cast<D2D_POINT_2F&>(center), centerRadiusX, centerRadiusY), d2dBrush, strokeWidth);
    }

    void Direct2DBackend::fillEllipse(FloatPoint center, float radiusX, float radiusY, const Brush& brush)
    {
        if (!m_isPainting || !m_renderTarget
            || isOutsideClip(FloatRect::FromCenter(center, { radiusX, radiusY })))
        {
            return;
        }

        ID2D1Brush* d2dBrush = getNativeBrushInternal(brush);
        if (!d2dBrush)
        {
            return;
        }

        m_renderTarget->FillEllipse(D2D1::Ellipse(reinterpret_cast<D2D_POINT_2F&>(center), radiusX, radiusY), d2dBrush);
    }

    // **A shadow is the distance field of its silhouette** - full inside, and outside it the
    // falloff of the distance to the outline, out to the reach. A rounded rectangle's distance
    // field is made of pieces a gradient states exactly. Beside a straight edge the distance grows
    // straight out, so the band of the reach's width along the edge is a linear gradient. Round
    // a corner it grows out from the arc's center, so the square from that center to the reach
    // past the arc is a radial gradient: full to the arc, the falloff beyond it, and the arc
    // itself drawn by the brush with no edge at all. Between them the silhouette is solid, cut
    // into rectangles the way the CPU painter cuts a rounded rectangle.
    //
    // Every piece is an axis-aligned rectangle, and every pixel falls in exactly one of them:
    // they are drawn **aliased**, so no edge pixel is shared between two pieces and painted twice
    // at the shadow's opacity, and what meets across a seam is the same value on both sides - the
    // one value the distance field has there. The pieces are the silhouette as
    // Canvas::castShadowDef states it: carried by the offset, grown by the spread, a round
    // corner growing with it, no corner past the middle of the shorter side. The brushes are
    // made for the call and let go with it, so the brush cache holds nothing of a shadow
    // whatever it does from one frame to the next.
    bool Direct2DBackend::castShadow(const RoundedRectangleParts& parts, const ShadowParams& shadow)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return false;
        }

        ID2D1Brush* solid = getNativeBrushInternal(SolidColor{ shadow.color });
        if (!solid)
        {
            return false;
        }

        const RoundedRectangleParts silhouette = shadow.silhouette(parts);
        const FloatRect& bounds = silhouette.bounds;
        if (bounds.empty())
            return true;
        CornerRadii radii = silhouette.radii;
        radii.clamp(0.0f, bounds.shortSide() / 2.0f);

        const float reach = shadow.blur;
        const float left = bounds.left;
        const float top = bounds.top;
        const float right = bounds.right;
        const float bottom = bounds.bottom;
        const float topLeft = radii.topLeft;
        const float topRight = radii.topRight;
        const float bottomRight = radii.bottomRight;
        const float bottomLeft = radii.bottomLeft;

        ComPtr<ID2D1GradientStopCollection> edgeRamp = shadowRamp(shadow, 0.0f, reach);
        if (!edgeRamp)
        {
            return false;
        }

        auto linearBrush = [&](FloatPoint start, FloatPoint end) -> ComPtr<ID2D1Brush> {
            ComPtr<ID2D1LinearGradientBrush> brush;
            m_renderTarget->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(
                    reinterpret_cast<const D2D1_POINT_2F&>(start),
                    reinterpret_cast<const D2D1_POINT_2F&>(end)),
                edgeRamp.Get(),
                brush.GetAddressOf());
            return brush;
        };
        auto radialBrush = [&](FloatPoint center, float radius) -> ComPtr<ID2D1Brush> {
            ComPtr<ID2D1GradientStopCollection> ramp = shadowRamp(shadow, radius, radius + reach);
            ComPtr<ID2D1RadialGradientBrush> brush;
            if (ramp)
            {
                m_renderTarget->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(
                        reinterpret_cast<const D2D1_POINT_2F&>(center),
                        D2D1::Point2F(0.0f, 0.0f),
                        radius + reach,
                        radius + reach),
                    ramp.Get(),
                    brush.GetAddressOf());
            }
            return brush;
        };
        auto fill = [&](const FloatRect& rect, ID2D1Brush* brush) {
            if (!rect.empty() && brush)
            {
                m_renderTarget->FillRectangle(nativeRect(rect), brush);
            }
        };

        const D2D1_ANTIALIAS_MODE restoreMode = m_renderTarget->GetAntialiasMode();
        m_renderTarget->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);

        // The solid: a band across the middle, a strip between the two corners of the top edge
        // and one of the bottom edge, and under the shorter corner of an edge the strip its
        // neighbor stands taller by.
        const float topBand = top + (std::max)(topLeft, topRight);
        const float bottomBand = bottom - (std::max)(bottomRight, bottomLeft);
        fill({ left, topBand, right, bottomBand }, solid);
        fill({ left + topLeft, top, right - topRight, topBand }, solid);
        fill({ left + bottomLeft, bottomBand, right - bottomRight, bottom }, solid);
        fill({ left, top + topLeft, left + topLeft, topBand }, solid);
        fill({ right - topRight, top + topRight, right, topBand }, solid);
        fill({ left, bottomBand, left + bottomLeft, bottom - bottomLeft }, solid);
        fill({ right - bottomRight, bottomBand, right, bottom - bottomRight }, solid);

        // The bands, each between the arcs of the two corners on its edge.
        fill({ left + topLeft, top - reach, right - topRight, top },
            linearBrush({ left, top }, { left, top - reach }).Get());
        fill({ left + bottomLeft, bottom, right - bottomRight, bottom + reach },
            linearBrush({ left, bottom }, { left, bottom + reach }).Get());
        fill({ left - reach, top + topLeft, left, bottom - bottomLeft },
            linearBrush({ left, top }, { left - reach, top }).Get());
        fill({ right, top + topRight, right + reach, bottom - bottomRight },
            linearBrush({ right, top }, { right + reach, top }).Get());

        // The corners, each the square from its arc's center out to the reach past the arc.
        fill({ left - reach, top - reach, left + topLeft, top + topLeft },
            radialBrush({ left + topLeft, top + topLeft }, topLeft).Get());
        fill({ right - topRight, top - reach, right + reach, top + topRight },
            radialBrush({ right - topRight, top + topRight }, topRight).Get());
        fill({ right - bottomRight, bottom - bottomRight, right + reach, bottom + reach },
            radialBrush({ right - bottomRight, bottom - bottomRight }, bottomRight).Get());
        fill({ left - reach, bottom - bottomLeft, left + bottomLeft, bottom + reach },
            radialBrush({ left + bottomLeft, bottom - bottomLeft }, bottomLeft).Get());

        m_renderTarget->SetAntialiasMode(restoreMode);
        return true;
    }

    template<typename Draw>
    void Direct2DBackend::drawVisiblePath(const PixelPath& path, const Matrix3x2* transform,
        const std::span<const PathDrawLayer> layers, Draw draw)
    {
        if (!m_isPainting || !m_renderTarget)
        {
            return;
        }

        D2D1_MATRIX_3X2_F ambient;
        m_renderTarget->GetTransform(&ambient);
        const D2D1_MATRIX_3X2_F placement = transform ? nestTransform(*transform, ambient) : ambient;
        if (isPathOutsideClip(path, std::bit_cast<Matrix3x2>(placement), m_clipBounds, layers))
        {
            return;
        }

        // Put the transform on the target so the brush and stroke follow the path.
        if (transform)
        {
            m_renderTarget->SetTransform(placement);
        }

        draw();
        if (transform)
        {
            m_renderTarget->SetTransform(ambient);
        }
    }

    void Direct2DBackend::fillPath(const PixelPath& path, const Brush& brush, const Matrix3x2* transform)
    {
        drawVisiblePath(path, transform, {}, [&] {
            if (ID2D1Brush* native = getNativeBrushInternal(brush))
            {
                const ComPtr<ID2D1PathGeometry> geometry = buildPathGeometry(path, true);
                m_renderTarget->FillGeometry(geometry.Get(), native);
            }
        });
    }

    void Direct2DBackend::drawPath(const PixelPath& path, const std::span<const PathDrawLayer> layers,
        const Matrix3x2* transform)
    {
        if (layers.empty())
        {
            return;
        }
        drawVisiblePath(path, transform, layers, [&] {
            ComPtr<ID2D1PathGeometry> fill;
            ComPtr<ID2D1PathGeometry> outline;
            for (const PathDrawLayer& layer : layers)
            {
                const PathRenderMode mode = layer.geometry.mode;
                const bool isFilled = mode == PathRenderMode::Fill || mode == PathRenderMode::Shadow;
                auto& geometry = isFilled ? fill : outline;
                if (!geometry)
                {
                    geometry = buildPathGeometry(path, isFilled);
                }
                if (!geometry)
                {
                    continue;
                }

                if (mode == PathRenderMode::OuterGlow || mode == PathRenderMode::Shadow)
                {
                    drawSoftEdge(*geometry.Get(), layer);
                }
                else if (ID2D1Brush* brush = getNativeBrushInternal(layer.brush))
                {
                    ID2D1StrokeStyle* style = isFilled ? nullptr
                        : strokeStyle(layer.geometry.strokeCap, StrokeJoin::Miter);
                    drawWithBlend(m_renderTarget, layer.blendMode, [&] {
                        if (isFilled)
                        {
                            m_renderTarget->FillGeometry(geometry.Get(), brush);
                        }
                        else
                        {
                            m_renderTarget->DrawGeometry(geometry.Get(), brush, layer.geometry.strokeWidth, style);
                        }
                    });
                }
            }
        });
    }

    // **A soft edge is a blur of the shape grown part of the way out**, the blur run on the GPU.
    // Built of strokes instead, one per pixel of reach, it had every stroke tessellated on the CPU.
    //
    // A Gaussian falls along a bell where the CPU backend's ramp falls along falloffAt's curve. The
    // shape is grown to where that curve stands at half, and the deviation is the one that falls as
    // steeply there: the reach over slope * sqrt(2 pi), the slope being 1 for Linear and sqrt(2)
    // for Smooth.
    //
    // The shape is recorded into a command list under the transform in force and drawn back
    // without it, so the deviation is in the target's pixels. The fill and the stroke that grows
    // it are recorded with copy blending: where they overlap, a translucent brush is laid once.
    void Direct2DBackend::drawSoftEdge(ID2D1Geometry& geometry, const PathDrawLayer& layer)
    {
        const float reach = layer.geometry.strokeWidth;
        if (reach <= 0.0f)
        {
            return;
        }
        ID2D1Brush* d2dBrush = getNativeBrushInternal(layer.brush);
        ComPtr<ID2D1DeviceContext> context;
        if (!d2dBrush || FAILED(m_renderTarget.As(&context)))
        {
            return;
        }

        const bool smooth = layer.geometry.falloff == GlowFalloff::Smooth;
        const float halfway = smooth ? 1.0f - 1.0f / std::numbers::sqrt2_v<float> : 0.5f;
        const float slope = smooth ? std::numbers::sqrt2_v<float> : 1.0f;
        D2D1_MATRIX_3X2_F transform;
        context->GetTransform(&transform);
        const float scale = std::sqrt(std::abs(transform._11 * transform._22
            - transform._12 * transform._21));
        const float deviation = reach * scale
            / (slope * std::sqrt(k_2Pi));

        ComPtr<ID2D1CommandList> shape;
        if (FAILED(context->CreateCommandList(shape.GetAddressOf())))
        {
            return;
        }
        ComPtr<ID2D1Image> target;
        context->GetTarget(target.GetAddressOf());
        const D2D1_PRIMITIVE_BLEND restoreBlend = context->GetPrimitiveBlend();
        context->SetTarget(shape.Get());
        context->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
        if (layer.geometry.mode == PathRenderMode::Shadow)
        {
            context->FillGeometry(&geometry, d2dBrush);
        }
        context->DrawGeometry(&geometry, d2dBrush, 2.0f * halfway * reach,
            strokeStyle(layer.geometry.strokeCap, StrokeJoin::Round));
        context->SetPrimitiveBlend(restoreBlend);
        context->SetTarget(target.Get());

        if (FAILED(shape->Close()))
        {
            return;
        }
        // A command list can replay the blur later. Only the window bitmap consumes it here.
        const bool reuse = target.Get() == m_targetBitmap.Get();
        ComPtr<ID2D1Effect> recordedBlur;
        ComPtr<ID2D1Effect>& blur = reuse ? m_softEdgeBlur : recordedBlur;
        if (!blur && FAILED(context->CreateEffect(CLSID_D2D1GaussianBlur, blur.GetAddressOf())))
        {
            return;
        }
        if (FAILED(blur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, deviation)))
        {
            // A rejected deviation needs the default radius of a fresh effect.
            if (FAILED(context->CreateEffect(CLSID_D2D1GaussianBlur, blur.ReleaseAndGetAddressOf())))
            {
                return;
            }
        }
        blur->SetInput(0, shape.Get());
        context->SetTransform(D2D1::IdentityMatrix());
        const D2D1_COMPOSITE_MODE composite = layer.blendMode == BlendMode::Additive
            ? D2D1_COMPOSITE_MODE_PLUS : D2D1_COMPOSITE_MODE_SOURCE_OVER;
        context->DrawImage(blur.Get(), nullptr, nullptr, D2D1_INTERPOLATION_MODE_LINEAR, composite);
        if (reuse)
        {
            blur->SetInput(0, nullptr);
        }
        context->SetTransform(transform);
    }

    // Sixteen steps of the falloff, which no reach a theme states can tell from the curve; the
    // shadow's own opacity is the top of the ramp.
    ComPtr<ID2D1GradientStopCollection> Direct2DBackend::shadowRamp(const ShadowParams& shadow, float from, float extent)
    {
        constexpr int k_steps = 16;
        if (extent <= 0.0f)
        {
            return nullptr;
        }

        const float opacity = shadow.color.opacity();
        std::vector<GradientStop> stops;
        stops.reserve(k_steps + 2);
        if (from > 0.0f)
        {
            stops.push_back({ 0.0f, shadow.color });
        }
        const float reach = extent - from;
        for (int step = 0; step <= k_steps; ++step)
        {
            const float t = static_cast<float>(step) / k_steps;
            stops.push_back({
                (from + t * reach) / extent,
                shadow.color.withOpacity(opacity * falloffAt(shadow.falloff, t))
            });
        }
        return gradientStops(stops);
    }

    // **A device can go away** under a running process - a driver reset, a driver update, a switch
    // between the GPUs of a hybrid machine, a session moving to or from a remote desktop - and
    // Direct2D reports it once, from EndDraw. The presenter counts its devices; a Direct2D device
    // built on one that has gone is dropped here and built on the next. The frame texture moves
    // on its own as well - every resize is a new one - and the target bitmap follows it.
    //
    // Called at the top of every frame rather than only after a loss, so the one path covers a
    // backend that never got a target at all.
    bool Direct2DBackend::ensureTarget(CompositionPresenter& presenter)
    {
        // The presenter's device is asked for before the generations are compared: a device that
        // went during the last present is built again here, and it is the new one this frame's
        // target has to stand on.
        ID3D11Device* d3dDevice = presenter.d3dDevice();
        if (!d3dDevice)
        {
            return false;
        }
        if (m_deviceContext && m_deviceGeneration != presenter.deviceGeneration())
        {
            discardTarget();
        }

        if (!m_deviceContext)
        {
            ComPtr<ID2D1Factory1> factory = getD2DFactory();
            if (!factory)
            {
                return false;
            }

            ComPtr<IDXGIDevice> dxgiDevice;
            HRESULT hr = d3dDevice->QueryInterface(__uuidof(IDXGIDevice),
                reinterpret_cast<void**>(dxgiDevice.GetAddressOf()));
            if (SUCCEEDED(hr))
            {
                hr = factory->CreateDevice(dxgiDevice.Get(), m_d2dDevice.GetAddressOf());
            }
            if (SUCCEEDED(hr))
            {
                hr = m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
                    m_deviceContext.GetAddressOf());
            }
            if (FAILED(hr))
            {
                m_deviceContext.Reset();
                m_d2dDevice.Reset();
                return false;
            }
            m_deviceGeneration = presenter.deviceGeneration();

            // Left at the system's own rendering params, which is what a target that is asked for
            // nothing in particular should draw with.
            m_deviceContext->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        }
        // Nothing is open at the top of a frame, so the target being drawn into is the window's.
        m_renderTarget = m_deviceContext;

        std::shared_ptr<ComposedFrame> frame = presenter.renderFrame(m_size);
        if (!frame)
        {
            return false;
        }
        if (frame != m_frame || !m_targetBitmap)
        {
            m_frame.reset();
            m_targetBitmap.Reset();
            const D2D1_BITMAP_PROPERTIES1 properties = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.0f, 96.0f);
            if (FAILED(m_deviceContext->CreateBitmapFromDxgiSurface(frame->surface(), &properties,
                m_targetBitmap.GetAddressOf())))
            {
                m_targetBitmap.Reset();
                return false;
            }
            m_deviceContext->SetTarget(m_targetBitmap.Get());
            m_frame = std::move(frame);

            // An image is the size of the surface it was drawn for, so none of them means anything
            // on a new one. A new frame texture holds nothing either, and the paint that meets one
            // is whole already: a size change is, and so is the paint after a device loss.
            m_images.clear();
            createStagingBitmap();
        }
        return true;
    }

    void Direct2DBackend::discardTarget()
    {
        m_brushCache.clear();
        m_softEdgeBlur.Reset();
        m_gradientStops.clear();
        m_previousGradientStops.clear();
        m_clipTypeStack.clear();
        m_opacityLayers = 0;
        m_imageStack.clear();
        // The images belong to the device that is going, so a caller holding one is told it has
        // gone by hasImage and builds it again.
        m_images.clear();
        m_d2dBitmap.Reset();
        m_renderTarget.Reset();
        m_frame.reset();
        m_retainedTarget.Reset();
        m_targetBitmap.Reset();
        m_deviceContext.Reset();
        m_d2dDevice.Reset();
        m_isPainting = false;
        m_baseClip = false;

        // The rendering params cache is kept: those are DirectWrite objects describing how to
        // rasterize, and no device holds them.

        // Asks for the frame that will attempt the rebuild. It is the request that starts the
        // recovery, not the one that guarantees a whole repaint - ensureTarget does that, for the
        // frame that actually succeeds.
        m_window->invalidateRect(nullptr);
    }

    void Direct2DBackend::createStagingBitmap()
    {
        if (!m_renderTarget || !hasArea(m_size))
        {
            m_d2dBitmap.Reset();
            return;
        }

        // A bitmap already at this size is on the current device - the only thing that releases it
        // is a size change or the loss of the device that owns it - so it is kept. Building it
        // unconditionally would allocate a second full surface every time the canvas states a size
        // it already holds, which is what it does once per form at construction.
        if (m_d2dBitmap)
        {
            D2D1_SIZE_U held = m_d2dBitmap->GetPixelSize();
            if (held.width == static_cast<UINT32>(m_size.x) && held.height == static_cast<UINT32>(m_size.y))
            {
                return;
            }
        }

        m_d2dBitmap.Reset();

        // Reports rather than throws: a device part way through going or coming back fails here,
        // and this runs inside the frame that is rebuilding. Callers guard on a null bitmap, and
        // EndDraw is what states the target has to be built again.
        D2D1_BITMAP_PROPERTIES props = { { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }, 96.0f, 96.0f };
        HRESULT hr = m_renderTarget->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(m_size.x), static_cast<UINT32>(m_size.y)), nullptr, 0, &props, m_d2dBitmap.GetAddressOf());
        if (FAILED(hr))
        {
            m_d2dBitmap.Reset();
        }
    }

    ID2D1BitmapRenderTarget* Direct2DBackend::image(int index)
    {
        if (index < 0 || !m_deviceContext || !m_targetBitmap)
        {
            return nullptr;
        }

        const std::size_t slot = static_cast<std::size_t>(index);
        while (m_images.size() <= slot)
        {
            m_images.emplace_back();
        }

        if (hasImage(index))
        {
            return m_images[slot].Get();
        }

        // Reports rather than throws: a device part way through going or coming back fails here,
        // and the caller draws to the surface instead of losing what it was about to draw.
        ComPtr<ID2D1BitmapRenderTarget>& stored = m_images[slot];
        stored.Reset();
        if (FAILED(m_deviceContext->CreateCompatibleRenderTarget(m_deviceContext->GetSize(), stored.GetAddressOf())))
        {
            stored.Reset();
            return nullptr;
        }

        return stored.Get();
    }

    // The outer texels are transparent, so clamping leaves everything beyond the glow clear.
    // Place the middle texel at the light, then stretch the two axes to their radii.
    [[nodiscard]] static ComPtr<ID2D1BitmapBrush> rectangleGlowBrush(ID2D1RenderTarget& target,
        const PointGlow& glow, const float radiusX)
    {
        constexpr int k_radius{ 128 };
        constexpr int k_side{ 2 * k_radius + 1 };
        constexpr float k_center{ k_radius + 0.5f };
        Bitmap pixels{ IntSize{ k_side, k_side } };
        const PixelView view = pixels.pixelView();
        view.fill(Color{});
        Cpu::RasterBuffers buffers;
        buffers.composite(view, PointGlow{
            .lightPos = { k_center, k_center },
            .lightColor = glow.lightColor,
            .lightSpread = k_radius,
            .shape = glow.shape
        }, nullptr, 1.0f, false);

        const D2D1_BITMAP_PROPERTIES properties = {
            { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }, 96.0f, 96.0f
        };
        ComPtr<ID2D1Bitmap> bitmap;
        if (FAILED(target.CreateBitmap(D2D1::SizeU(k_side, k_side), pixels.data(),
            k_side * sizeof(Color), &properties, bitmap.GetAddressOf())))
        {
            return {};
        }
        const float scaleX = radiusX / k_radius;
        const float scaleY = glow.lightSpread / k_radius;
        const D2D1_MATRIX_3X2_F transform = D2D1::Matrix3x2F(scaleX, 0.0f, 0.0f, scaleY,
            glow.lightPos.x - k_center * scaleX, glow.lightPos.y - k_center * scaleY);
        ComPtr<ID2D1BitmapBrush> brush;
        if (FAILED(target.CreateBitmapBrush(bitmap.Get(), D2D1::BitmapBrushProperties(),
            D2D1::BrushProperties(1.0f, transform), brush.GetAddressOf())))
        {
            return {};
        }
        return brush;
    }

    ID2D1Brush* Direct2DBackend::getNativeBrushInternal(const Brush& brush)
    {
        if (!m_renderTarget)
        {
            return nullptr;
        }

        // 1. Lookup in Unified Cache
        auto it = m_brushCache.find(brush);
        if (it != m_brushCache.end())
        {
            return it->second.Get();
        }

        // 2. Resource Allocation on cache-miss with safety guards
        ComPtr<ID2D1Brush> nativeBrush;
        const auto createRadialBrush = [&](const RadialGradient& gradient) {
            const ComPtr<ID2D1GradientStopCollection> stops = gradientStops(gradient.stops);
            if (!stops)
                return;

            ComPtr<ID2D1RadialGradientBrush> radialBrush;
            const HRESULT hr = m_renderTarget->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(
                    reinterpret_cast<const D2D1_POINT_2F&>(gradient.center),
                    reinterpret_cast<const D2D1_POINT_2F&>(gradient.offset),
                    gradient.radiusX, gradient.radiusY),
                stops.Get(), radialBrush.GetAddressOf());
            if (SUCCEEDED(hr) && radialBrush)
            {
                radialBrush->QueryInterface(IID_PPV_ARGS(nativeBrush.GetAddressOf()));
            }
        };
        std::visit([&](const auto& arg){
            using T = std::decay_t<decltype(arg)>;

            if constexpr (std::is_same_v<T, SolidColor>)
            {
                ComPtr<ID2D1SolidColorBrush> solidBrush;
                HRESULT hr = m_renderTarget->CreateSolidColorBrush(
                    D2D1::ColorF(arg.color.asUint() & 0xFFFFFF, arg.color.opacity()),
                    solidBrush.GetAddressOf()
                );
                if (SUCCEEDED(hr) && solidBrush)
                {
                    solidBrush->QueryInterface(IID_PPV_ARGS(nativeBrush.GetAddressOf()));
                }
            }
            else if constexpr (std::is_same_v<T, LinearGradient>)
            {
                ComPtr<ID2D1GradientStopCollection> stopCollection = gradientStops(arg.stops);
                if (stopCollection)
                {
                    ComPtr<ID2D1LinearGradientBrush> linearBrush;
                    HRESULT hr = m_renderTarget->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(reinterpret_cast<const D2D1_POINT_2F&>(arg.startPoint), reinterpret_cast<const D2D1_POINT_2F&>(arg.endPoint)),
                        stopCollection.Get(),
                        linearBrush.GetAddressOf()
                    );
                    if (SUCCEEDED(hr) && linearBrush)
                    {
                        linearBrush->QueryInterface(IID_PPV_ARGS(nativeBrush.GetAddressOf()));
                    }
                }
            }
            else if constexpr (std::is_same_v<T, RadialGradient>)
            {
                createRadialBrush(arg);
            }
            else if constexpr (std::is_same_v<T, PointGlow>)
            {
                if (arg.lightSpread <= 0.0f)
                    return;
                const float radiusX = arg.xRatio > 0.0f ? arg.lightSpread / arg.xRatio : arg.lightSpread;
                if (arg.shape != GlowShape::Circle)
                {
                    nativeBrush = rectangleGlowBrush(*m_renderTarget.Get(), arg, radiusX);
                    return;
                }
                RadialGradient gradient = RadialGradient::Simple(arg.lightPos, arg.lightSpread,
                    arg.lightColor, arg.lightColor.withOpacity(0.0f));
                gradient.radiusX = radiusX;
                createRadialBrush(gradient);
            }
        }, brush);

        if (!nativeBrush)
        {
            return nullptr;
        }

        m_brushCache[brush] = nativeBrush;
        return nativeBrush.Get();
    }

    std::size_t Direct2DBackend::GradientStopsHash::operator()(const GradientStops& stops) const
    {
        std::size_t hash = stops.size();
        for (const GradientStop& stop : stops)
        {
            hash = hash * 31 + std::hash<float>{}(stop.position);
            hash = hash * 31 + std::hash<ColorAsUint>{}(stop.color.asUint());
        }
        return hash;
    }

    Direct2DBackend::GradientCache& Direct2DBackend::gradientCache()
    {
        std::any* storage = gradientPalette();
        if (!storage || !m_d2dDevice)
        {
            return m_gradientStops;
        }

        // A palette can outlive the device that created its collections.
        struct Palette
        {
            ComPtr<ID2D1Device> device{};
            GradientCache entries{};
        };
        auto* palette = std::any_cast<Palette>(storage);
        if (!palette || palette->device.Get() != m_d2dDevice.Get())
        {
            palette = &storage->emplace<Palette>();
            palette->device = m_d2dDevice;
        }
        return palette->entries;
    }

    ComPtr<ID2D1GradientStopCollection> Direct2DBackend::gradientStops(const GradientStops& stops)
    {
        constexpr std::size_t k_generationSize{ 256 };
        constexpr std::size_t k_paletteLimit{ 512 };
        constexpr std::size_t k_maxCachedStops{ 32 };
        GradientCache* cache = stops.size() <= k_maxCachedStops ? &gradientCache() : nullptr;
        if (cache)
        {
            if (const auto found = cache->find(stops); found != cache->end())
            {
                return found->second;
            }
            if (cache == &m_gradientStops)
            {
                if (m_gradientStops.size() == k_generationSize)
                {
                    m_previousGradientStops.clear();
                    m_previousGradientStops.swap(m_gradientStops);
                }
                if (auto previous = m_previousGradientStops.extract(stops))
                {
                    return m_gradientStops.insert(std::move(previous)).position->second;
                }
            }
            else if (cache->size() == k_paletteLimit)
            {
                cache->clear();
            }
        }
        std::vector<D2D1_GRADIENT_STOP> d2dStops;
        d2dStops.reserve(stops.size());
        for (const auto& stop : stops)
        {
            d2dStops.push_back({ stop.position, D2D1::ColorF(stop.color.asUint() & 0xFFFFFF, stop.color.opacity()) });
        }

        ComPtr<ID2D1GradientStopCollection> collection;
        checkHr(m_renderTarget->CreateGradientStopCollection(d2dStops.data(), static_cast<UINT32>(d2dStops.size()), D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, collection.GetAddressOf()));
        if (cache)
        {
            cache->emplace(stops, collection);
        }
        return collection;
    }

    ComPtr<ID2D1PathGeometry> Direct2DBackend::buildPathGeometry(const PixelPath& path, bool isFilled)
    {
        ComPtr<ID2D1Factory> factory = getD2DFactory();

        ComPtr<ID2D1PathGeometry> d2dPath;
        checkHr(factory->CreatePathGeometry(d2dPath.GetAddressOf()));

        ComPtr<ID2D1GeometrySink> sink;
        checkHr(d2dPath->Open(sink.GetAddressOf()));

        // **SVG's fill rule, not Direct2D's default.** A geometry sink starts at alternate, which
        // is even-odd; SVGs initial fill-rule is nonzero, and only a path that asks for even-odd
        // takes it. The mode is stated before any figure is begun, as the sink requires.
        sink->SetFillMode(path.fillRule() == FillRule::EvenOdd
            ? D2D1_FILL_MODE_ALTERNATE
            : D2D1_FILL_MODE_WINDING);

        bool figureOpen = false;
        bool afterClose = false;

        auto beginFigure = [&](FloatPoint pt){
            if (figureOpen)
            {
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
            }
            sink->BeginFigure(reinterpret_cast<const D2D1_POINT_2F&>(pt), isFilled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
            figureOpen = true;
            afterClose = false;
        };

        // A segment after a close starts a new figure where the closed one started.
        auto joinFigure = [&](FloatPoint start){
            if (afterClose)
                beginFigure(start);
            return figureOpen;
        };

        // Direct2D draws the arc itself, given the radii grown as the CPU backend grows them.
        auto addArc = [&](FloatPoint start, const PathCommand& arc){
            const FloatPoint end = arc.p1;
            const std::optional<ArcEllipse> ellipse = arcEllipse(start, arc);
            if (!ellipse)
            {
                sink->AddLine(reinterpret_cast<const D2D1_POINT_2F&>(end));
                return;
            }
            const D2D1_ARC_SEGMENT segment = {
                reinterpret_cast<const D2D1_POINT_2F&>(end),
                { ellipse->radii.x, ellipse->radii.y },
                arc.p3.x,
                arc.arcSweep == ArcSweep::Clockwise ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                arc.arcSize == ArcSize::Large ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL
            };
            sink->AddArc(&segment);
        };

        path.visitAbsolute([&](FloatPoint start, const PathCommand& command) {
            switch (command.type)
            {
                case PathCommandType::MoveTo:
                    beginFigure(command.p1);
                    break;

                case PathCommandType::LineTo:
                    if (joinFigure(start))
                        sink->AddLine(reinterpret_cast<const D2D1_POINT_2F&>(command.p1));
                    break;

                case PathCommandType::QuadTo:
                    if (joinFigure(start))
                    {
                        const D2D1_QUADRATIC_BEZIER_SEGMENT quad = {
                            reinterpret_cast<const D2D1_POINT_2F&>(command.p1),
                            reinterpret_cast<const D2D1_POINT_2F&>(command.p2)
                        };
                        sink->AddQuadraticBezier(&quad);
                    }
                    break;

                case PathCommandType::CubicTo:
                    if (joinFigure(start))
                    {
                        const D2D1_BEZIER_SEGMENT cubic = {
                            reinterpret_cast<const D2D1_POINT_2F&>(command.p1),
                            reinterpret_cast<const D2D1_POINT_2F&>(command.p2),
                            reinterpret_cast<const D2D1_POINT_2F&>(command.p3)
                        };
                        sink->AddBezier(&cubic);
                    }
                    break;

                case PathCommandType::ArcTo:
                    if (joinFigure(start))
                        addArc(start, command);
                    break;

                case PathCommandType::Close:
                    if (figureOpen)
                    {
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        figureOpen = false;
                        afterClose = true;
                    }
                    break;

                default:
                    noReach("Unexpected relative path command");
            }
        });

        if (figureOpen)
        {
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
        }

        checkHr(sink->Close());
        return d2dPath;
    }

    ID2D1StrokeStyle* Direct2DBackend::strokeStyle(StrokeCap strokeCap, StrokeJoin strokeJoin)
    {
        CapStyles& styles = strokeJoin == StrokeJoin::Round ? m_roundJoined : m_miterJoined;
        ComPtr<ID2D1StrokeStyle>* style = &styles.round;
        D2D1_CAP_STYLE d2dCap = D2D1_CAP_STYLE_ROUND;
        switch (strokeCap)
        {
            case StrokeCap::Round:
                break;
            case StrokeCap::Butt:
                style = &styles.butt;
                d2dCap = D2D1_CAP_STYLE_FLAT;
                break;
            case StrokeCap::Square:
                style = &styles.square;
                d2dCap = D2D1_CAP_STYLE_SQUARE;
                break;
        }

        if (!*style)
        {
            // A plain stroke takes miter joins, as Direct2D strokes with no style: a partial
            // outline's square corners are drawn by them.
            const D2D1_LINE_JOIN d2dJoin =
                strokeJoin == StrokeJoin::Round ? D2D1_LINE_JOIN_ROUND : D2D1_LINE_JOIN_MITER;
            const D2D1_STROKE_STYLE_PROPERTIES properties =
                D2D1::StrokeStyleProperties(d2dCap, d2dCap, d2dCap, d2dJoin);
            ComPtr<ID2D1Factory> factory = getD2DFactory();
            checkHr(factory->CreateStrokeStyle(properties, nullptr, 0, style->GetAddressOf()));
        }
        return style->Get();
    }

}
