module;
#include "Windows.Headers.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dcomp.lib")
export module ClaFi.Platform.Windows.Composition;

import ClaFi.Platform.Windows.Diagnostic;
import ClaFi.Diagnostic.Options;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Windows
{
    using Microsoft::WRL::ComPtr;

    // The pixels of a composed window, hung on a DirectComposition visual. See Platform
    export class CompositionPresenter
    {
    public:
        explicit CompositionPresenter(HWND);
        ~CompositionPresenter();
        // The size of the swap chain - the window's client area. Contents are not kept across a
        // resize; the caller repaints whole, which it does anyway for a window that changed size.
        void resize(IntSize);
        // The device everything is built on, made on demand. Null when none can be made.
        [[nodiscard]] ID3D11Device* d3dDevice();
        // Increments each time the presenter creates a device.
        [[nodiscard]] unsigned deviceGeneration() const { return m_deviceGeneration; }
        // **The frame texture**, at the size of the whole surface, for a backend that draws on the
        // device. Made or remade to the size asked for; its contents are then undefined. Null
        // when there is no device.
        [[nodiscard]] IDXGISurface* renderSurface(IntSize);
        // Copies sourceRect of the bitmap into the back buffer at destination, and presents.
        // A present holds the thread while the chain has no room for another frame, until the
        // compositor takes one; a caller inside a resize step is paced so that it never has to -
        // see FormWindow's WM_SIZE.
        [[nodiscard]] bool present(const Graphics::Bitmap& source, const IntRect& sourceRect,
            IntPoint destination);
        // The same from the frame texture.
        [[nodiscard]] bool presentSurface(const IntRect& sourceRect, IntPoint destination);
        void setOpacity(float);
        void setMeasuringFrames(bool value) { m_isMeasuringFrames = value; }
        [[nodiscard]] bool usingHardware() const { return m_isHardwareAccelerated; }
        void stageNextFrame() { m_isStagingFrame = true; }
        [[nodiscard]] bool publishStagedFrame() { return !m_isStagingFrame || commit(); }
    private:
        [[nodiscard]] bool ensureDevice();
        void discardDevice();
        [[nodiscard]] bool ensureSwapChain();
        [[nodiscard]] bool commit();
        // Copy the region from the bitmap, or from the frame texture when bitmap is null.
        // The destination is the top left of that region in swap chain coordinates.
        [[nodiscard]] bool presentFrom(const Graphics::Bitmap* bitmap, IntSize sourceSize,
            IntRect sourceRect, IntPoint destination);
        void upload(ID3D11Texture2D&, const Graphics::Bitmap& source, const IntRect& sourceRect,
            IntPoint destination) const;
        void copy(ID3D11Texture2D& into, ID3D11Texture2D& from, const IntRect& sourceRect,
            IntPoint destination) const;
    private:
        static constexpr UINT k_bufferCount = 2;
        HWND m_window;
        IntSize m_requestedSwapChainSize{};
        IntSize m_swapChainSize{};
        IntSize m_frameSize{};
        float m_opacity{ 1.0f };
        unsigned m_deviceGeneration{ 0 };
        // The next back buffer also needs the changes from the previous frame.
        IntRect m_previousDirtyRect{};
        UINT m_buffersNeedingFullCopy{ k_bufferCount };
        bool m_isStagingFrame{ false };
        bool m_isMeasuringFrames{};
        bool m_isHardwareAccelerated{};
        HANDLE m_frameCompleteEvent{};
        ComPtr<IDXGIDevice2> m_dxgiDevice;
        ComPtr<ID3D11Device> m_d3dDevice;
        ComPtr<ID3D11DeviceContext> m_d3dContext;
        ComPtr<IDXGISwapChain1> m_swapChain;
        ComPtr<IDXGISwapChain1> m_stagedSwapChain;
        ComPtr<ID3D11Texture2D> m_frameTexture;
        ComPtr<IDXGISurface> m_frameSurface;
        ComPtr<IDCompositionDevice> m_compositionDevice;
        ComPtr<IDCompositionTarget> m_target;
        ComPtr<IDCompositionVisual> m_visual;
        ComPtr<IDCompositionEffectGroup> m_opacityEffect;
    };
}

//-----------------------------------------------------------------------------

namespace ClaFi::PlatformImplementation::Windows
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        // The call made, and a wait of a millisecond or more in it said to the debugger's output.
        template <std::invocable Call>
        HRESULT timedCall(const wchar_t* name, HWND window, Call&& call)
        {
            if constexpr (Diagnostic::Options::logPresentWait())
            {
                const Clock::time_point startedAt = Clock::now();
                const HRESULT hr = call();
                const double waitedMs =
                    std::chrono::duration<double, std::milli>(Clock::now() - startedAt).count();
                if (waitedMs >= 1.0)
                {
                    logStep(std::format(L"{} {} waited {:.1f} ms",
                        static_cast<const void*>(window), name, waitedMs));
                }
                return hr;
            }
            else
            {
                return call();
            }
        }
    }

    CompositionPresenter::CompositionPresenter(HWND window)
        :
        m_window{ window }
    {
    }

    CompositionPresenter::~CompositionPresenter()
    {
        if (m_frameCompleteEvent)
            ::CloseHandle(m_frameCompleteEvent);
    }

    void CompositionPresenter::resize(IntSize value)
    {
        m_requestedSwapChainSize = IntSize{}.componentMax(value);
    }

    ID3D11Device* CompositionPresenter::d3dDevice()
    {
        if (!ensureDevice())
            return nullptr;
        return m_d3dDevice.Get();
    }

    IDXGISurface* CompositionPresenter::renderSurface(IntSize size)
    {
        if (!ensureDevice() || !hasArea(size))
            return nullptr;
        if (m_frameSurface && m_frameSize == size)
            return m_frameSurface.Get();

        m_frameSurface.Reset();
        m_frameTexture.Reset();
        m_frameSize = {};

        D3D11_TEXTURE2D_DESC description{};
        description.Width = static_cast<UINT>(size.x);
        description.Height = static_cast<UINT>(size.y);
        description.MipLevels = 1;
        description.ArraySize = 1;
        description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        description.SampleDesc.Count = 1;
        description.Usage = D3D11_USAGE_DEFAULT;
        description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        HRESULT hr = m_d3dDevice->CreateTexture2D(&description, nullptr, &m_frameTexture);
        if (SUCCEEDED(hr))
            hr = m_frameTexture.As(&m_frameSurface);
        if (FAILED(hr))
        {
            discardDevice();
            return nullptr;
        }
        m_frameSize = size;
        return m_frameSurface.Get();
    }

    bool CompositionPresenter::present(const Graphics::Bitmap& source, const IntRect& sourceRect,
        IntPoint destination)
    {
        return presentFrom(&source, source.size(), sourceRect, destination);
    }

    bool CompositionPresenter::presentSurface(const IntRect& sourceRect, IntPoint destination)
    {
        if (!m_frameTexture)
            return false;
        return presentFrom(nullptr, m_frameSize, sourceRect, destination);
    }

    void CompositionPresenter::setOpacity(float value)
    {
        m_opacity = value;
        if (!m_opacityEffect)
        {
            return;
        }
        checkHr(m_opacityEffect->SetOpacity(value));
        if (!m_isStagingFrame)
        {
            std::ignore = commit();
        }
    }

    // **Hardware first, warp second.** A session without a usable GPU - a remote desktop, a virtual
    // machine, a driver mid-update - still composes, only in software.
    bool CompositionPresenter::ensureDevice()
    {
        if (m_compositionDevice)
            return true;

        constexpr UINT k_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        HRESULT hr = ::D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, k_flags,
            nullptr, 0, D3D11_SDK_VERSION, &m_d3dDevice, nullptr, &m_d3dContext);
        m_isHardwareAccelerated = SUCCEEDED(hr);
        if (FAILED(hr))
            hr = ::D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, k_flags,
                nullptr, 0, D3D11_SDK_VERSION, &m_d3dDevice, nullptr, &m_d3dContext);
        if (FAILED(hr))
        {
            discardDevice();
            return false;
        }

        ComPtr<IDXGIDevice> dxgiDevice;
        hr = m_d3dDevice.As(&dxgiDevice);
        if (SUCCEEDED(hr))
            hr = ::DCompositionCreateDevice(dxgiDevice.Get(), __uuidof(IDCompositionDevice),
                reinterpret_cast<void**>(m_compositionDevice.GetAddressOf()));
        if (SUCCEEDED(hr))
            hr = m_compositionDevice->CreateTargetForHwnd(m_window, TRUE, &m_target);
        if (SUCCEEDED(hr))
            hr = m_compositionDevice->CreateVisual(&m_visual);
        if (SUCCEEDED(hr))
            hr = m_compositionDevice->CreateEffectGroup(&m_opacityEffect);
        if (SUCCEEDED(hr))
            hr = m_opacityEffect->SetOpacity(m_opacity);
        if (SUCCEEDED(hr))
            hr = m_visual->SetEffect(m_opacityEffect.Get());
        if (SUCCEEDED(hr))
            hr = m_target->SetRoot(m_visual.Get());
        if (FAILED(hr))
        {
            discardDevice();
            return false;
        }
        ++m_deviceGeneration;
        return true;
    }

    void CompositionPresenter::discardDevice()
    {
        m_dxgiDevice.Reset();
        m_frameSurface.Reset();
        m_frameTexture.Reset();
        m_frameSize = {};
        m_swapChain.Reset();
        m_stagedSwapChain.Reset();
        m_swapChainSize = {};
        m_buffersNeedingFullCopy = k_bufferCount;
        m_opacityEffect.Reset();
        m_visual.Reset();
        m_target.Reset();
        m_compositionDevice.Reset();
        m_d3dContext.Reset();
        m_d3dDevice.Reset();
    }

    // Never made at zero: a window between sizes has nothing to show and a zero chain is an error.
    bool CompositionPresenter::ensureSwapChain()
    {
        if (!hasArea(m_requestedSwapChainSize))
        {
            return false;
        }
        ComPtr<IDXGISwapChain1>& swapChain = m_isStagingFrame ? m_stagedSwapChain : m_swapChain;
        if (swapChain && m_swapChainSize == m_requestedSwapChainSize)
        {
            return true;
        }

        HRESULT hr;
        if (!swapChain)
        {
            ComPtr<IDXGIDevice> dxgiDevice;
            ComPtr<IDXGIAdapter> adapter;
            ComPtr<IDXGIFactory2> factory;
            hr = m_d3dDevice.As(&dxgiDevice);
            if (SUCCEEDED(hr))
                hr = dxgiDevice->GetAdapter(&adapter);
            if (SUCCEEDED(hr))
                hr = adapter->GetParent(__uuidof(IDXGIFactory2),
                    reinterpret_cast<void**>(factory.GetAddressOf()));

            DXGI_SWAP_CHAIN_DESC1 description{};
            description.Width = static_cast<UINT>(m_requestedSwapChainSize.x);
            description.Height = static_cast<UINT>(m_requestedSwapChainSize.y);
            description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            description.SampleDesc.Count = 1;
            description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            description.BufferCount = k_bufferCount;
            description.Scaling = DXGI_SCALING_STRETCH;
            description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            description.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            if (SUCCEEDED(hr))
            {
                hr = factory->CreateSwapChainForComposition(m_d3dDevice.Get(), &description,
                    nullptr, &swapChain);
            }
            if (SUCCEEDED(hr) && !m_isStagingFrame)
            {
                hr = m_visual->SetContent(swapChain.Get());
                if (SUCCEEDED(hr))
                {
                    hr = m_compositionDevice->Commit();
                }
            }
        }
        else
        {
            hr = timedCall(L"ResizeBuffers", m_window, [this, &swapChain]() {
                return swapChain->ResizeBuffers(0, static_cast<UINT>(m_requestedSwapChainSize.x),
                    static_cast<UINT>(m_requestedSwapChainSize.y), DXGI_FORMAT_UNKNOWN, 0);
            });
        }

        if (FAILED(hr))
        {
            discardDevice();
            return false;
        }
        m_swapChainSize = m_requestedSwapChainSize;
        m_buffersNeedingFullCopy = k_bufferCount;
        return true;
    }

    bool CompositionPresenter::commit()
    {
        m_isStagingFrame = false;
        if (!m_compositionDevice)
        {
            return false;
        }
        if (m_stagedSwapChain)
        {
            // Wait for the uploads before exposing the chain, then align the visual swap and
            // the caller's move to the start of the next composition interval.
            ComPtr<IDXGIDevice2> dxgiDevice;
            HANDLE uploaded = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
            bool ready = false;
            if (uploaded)
            {
                if (SUCCEEDED(m_d3dDevice.As(&dxgiDevice))
                    && SUCCEEDED(dxgiDevice->EnqueueSetEvent(uploaded)))
                {
                    ready = ::WaitForSingleObject(uploaded, INFINITE) == WAIT_OBJECT_0;
                }
                ::CloseHandle(uploaded);
            }
            if (!ready)
            {
                discardDevice();
                return false;
            }
            ::DwmFlush();
            if (FAILED(m_visual->SetContent(m_stagedSwapChain.Get())))
            {
                discardDevice();
                return false;
            }
        }
        if (FAILED(m_compositionDevice->Commit()))
        {
            discardDevice();
            return false;
        }
        if (m_stagedSwapChain)
        {
            m_swapChain = std::move(m_stagedSwapChain);
        }
        return true;
    }

    bool CompositionPresenter::presentFrom(const Graphics::Bitmap* bitmap, IntSize sourceSize,
        IntRect sourceRect, IntPoint destination)
    {
        if (!ensureDevice() || !ensureSwapChain())
            return false;

        // Held inside both the source and the chain: a resize can leave the two a frame apart.
        const IntRect chainBounds = IntRect::FromSize(m_swapChainSize);
        const IntPoint sourceToSwapChainOffset = destination - sourceRect.topLeft();
        IntRect chainTarget = sourceRect;
        chainTarget.offset(sourceToSwapChainOffset);
        if (!chainTarget.intersectWith(chainBounds))
            return true;

        // **The new frame's rect and what this buffer missed**, both from the source, which holds
        // the whole current frame; the runtime is told the same rect, since that is what changed in
        // this buffer.
        IntRect copyTarget = chainTarget;
        if (m_buffersNeedingFullCopy > 0)
        {
            copyTarget = chainBounds;
        }
        else
        {
            copyTarget.unionWith(m_previousDirtyRect);
        }
        IntRect copySource = copyTarget;
        copySource.offset(-sourceToSwapChainOffset);
        copySource.intersectWith(IntRect::FromSize(sourceSize));
        copyTarget = copySource;
        copyTarget.offset(sourceToSwapChainOffset);
        if (copyTarget.empty())
        {
            return true;
        }

        RECT dirty = { copyTarget.left, copyTarget.top, copyTarget.right, copyTarget.bottom };
        DXGI_PRESENT_PARAMETERS parameters{};
        parameters.DirtyRectsCount = 1;
        parameters.pDirtyRects = &dirty;
        IDXGISwapChain1* swapChain = m_isStagingFrame ? m_stagedSwapChain.Get() : m_swapChain.Get();
        // Both buffers on an unattached chain need pixels. DirectComposition can read either one
        // when it first takes the chain.
        const UINT presentCount = m_isStagingFrame && m_buffersNeedingFullCopy == k_bufferCount
            ? k_bufferCount : 1;
        for (UINT i = 0; i < presentCount; ++i)
        {
            ComPtr<ID3D11Texture2D> backBuffer;
            HRESULT result = swapChain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
            if (FAILED(result))
            {
                discardDevice();
                return false;
            }
            if (bitmap)
            {
                upload(*backBuffer.Get(), *bitmap, copySource, copyTarget.topLeft());
            }
            else
            {
                copy(*backBuffer.Get(), *m_frameTexture.Get(), copySource, copyTarget.topLeft());
            }
            const UINT syncInterval = !m_isMeasuringFrames && i + 1 == presentCount ? 1 : 0;
            result = timedCall(L"Present1", m_window, [&]() {
                return swapChain->Present1(syncInterval, 0, &parameters);
            });
            if (FAILED(result))
            {
                discardDevice();
                return false;
            }
            if (m_buffersNeedingFullCopy > 0)
            {
                --m_buffersNeedingFullCopy;
            }
        }
        m_previousDirtyRect = chainTarget;
        if (m_isMeasuringFrames)
        {
            if (!bitmap && !m_isHardwareAccelerated)
                return false;
            // Present can return while the device is still drawing. Blocking here also
            // keeps time spent waiting for the GPU out of the process CPU measurement.
            if (!m_dxgiDevice && FAILED(m_d3dDevice.As(&m_dxgiDevice)))
                return false;
            if (!m_frameCompleteEvent)
                m_frameCompleteEvent = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
            return m_frameCompleteEvent
                && SUCCEEDED(m_dxgiDevice->EnqueueSetEvent(m_frameCompleteEvent))
                && ::WaitForSingleObject(m_frameCompleteEvent, 2000) == WAIT_OBJECT_0;
        }
        return true;
    }

    void CompositionPresenter::upload(ID3D11Texture2D& texture, const Graphics::Bitmap& source,
        const IntRect& sourceRect, IntPoint destination) const
    {
        if (sourceRect.empty())
            return;
        const D3D11_BOX box{
            static_cast<UINT>(destination.x),
            static_cast<UINT>(destination.y),
            0,
            static_cast<UINT>(destination.x + sourceRect.width()),
            static_cast<UINT>(destination.y + sourceRect.height()),
            1
        };
        const Color* pixels = source.pixel(sourceRect.left, sourceRect.top);
        m_d3dContext->UpdateSubresource(&texture, 0, &box, pixels,
            static_cast<UINT>(source.stride() * sizeof(Color)), 0);
    }

    void CompositionPresenter::copy(ID3D11Texture2D& into, ID3D11Texture2D& from,
        const IntRect& sourceRect, IntPoint destination) const
    {
        if (sourceRect.empty())
            return;
        const D3D11_BOX box{
            static_cast<UINT>(sourceRect.left),
            static_cast<UINT>(sourceRect.top),
            0,
            static_cast<UINT>(sourceRect.right),
            static_cast<UINT>(sourceRect.bottom),
            1
        };
        m_d3dContext->CopySubresourceRegion(&into, 0,
            static_cast<UINT>(destination.x), static_cast<UINT>(destination.y), 0, &from, 0, &box);
    }
}
