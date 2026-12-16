module;
#include "Windows.Headers.h"
#include <ole2.h>
#include <ShlObj.h>
#include <shellapi.h>
#include <wrl/implements.h>
module ClaFi.Platform.Windows.FormWindow;

import ClaFi.Platform.Windows.Window;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Windows
{
    namespace
    {
        using namespace Microsoft::WRL;

        class FileDragSource final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IDropSource>
        {
        public:
            DWORD button{ MK_LBUTTON };
            HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape, DWORD keys) override;
            HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override;
        };

        HRESULT FileDragSource::QueryContinueDrag(const BOOL escape, const DWORD keys)
        {
            if (escape)
            {
                return DRAGDROP_S_CANCEL;
            }
            return keys & button ? S_OK : DRAGDROP_S_DROP;
        }

        HRESULT FileDragSource::GiveFeedback(DWORD)
        {
            return DRAGDROP_S_USEDEFAULTCURSORS;
        }

        // The source event lives through the OLE loop. Each return to a window on this thread
        // can use the original tile and press point without asking the shell for its image.
        struct ActiveFileDrag
        {
            IDataObject* data{};
            const FileDragEvent* event{};
        };

        thread_local ActiveFileDrag s_dragSource{};

        [[nodiscard]] ComPtr<IDataObject> fileData(const std::vector<std::filesystem::path>& paths)
        {
            using ShellItem = std::unique_ptr<std::remove_pointer_t<PIDLIST_ABSOLUTE>, decltype(&::ILFree)>;
            std::vector<ShellItem> items;
            items.reserve(paths.size());
            std::vector<PCIDLIST_ABSOLUTE> ids;
            for (const auto& path : paths)
            {
                PIDLIST_ABSOLUTE id{};
                if (FAILED(::SHParseDisplayName(path.c_str(), nullptr, &id, 0, nullptr)))
                {
                    return {};
                }
                items.emplace_back(id, &::ILFree);
                ids.push_back(id);
            }
            ComPtr<IShellItemArray> files;
            ComPtr<IDataObject> data;
            if (SUCCEEDED(::SHCreateShellItemArrayFromIDLists(static_cast<UINT>(ids.size()), ids.data(), &files)))
            {
                files->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data));
            }
            return data;
        }

        void setDragImage(IDataObject& data, const FileDragEvent& drag)
        {
            const Graphics::Bitmap& image = drag.image;
            ComPtr<IDragSourceHelper2> helper;
            if (image.empty() || FAILED(::CoCreateInstance(CLSID_DragDropHelper, nullptr,
                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&helper))))
            {
                return;
            }

            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = image.width();
            info.bmiHeader.biHeight = -image.height();
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            void* pixels{};
            HBITMAP bitmap = ::CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
            if (!bitmap)
            {
                return;
            }

            // The tile is opaque. A window back buffer can leave the alpha byte unset.
            const std::size_t count = static_cast<std::size_t>(image.width()) * image.height();
            std::transform(image.data(), image.data() + count, static_cast<Color*>(pixels), [](Color pixel) {
                pixel.alpha = 255;
                return pixel;
            });
            SHDRAGIMAGE preview{
                .sizeDragImage = { image.width(), image.height() },
                .ptOffset = { std::clamp(drag.hotspot.x, 0, image.width() - 1),
                    std::clamp(drag.hotspot.y, 0, image.height() - 1) },
                .hbmpDragImage = bitmap,
                .crColorKey = CLR_NONE
            };
            helper->SetFlags(DSH_ALLOWDROPDESCRIPTIONTEXT);
            if (FAILED(helper->InitializeFromBitmap(&preview, &data)))
            {
                ::DeleteObject(bitmap);
            }
        }

        template<typename T>
        void setDropData(IDataObject& data, const wchar_t* name, const T& value)
        {
            const auto code = static_cast<CLIPFORMAT>(::RegisterClipboardFormatW(name));
            if (!code)
            {
                return;
            }
            FORMATETC format{ code, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM medium{};
            medium.tymed = TYMED_HGLOBAL;
            medium.hGlobal = ::GlobalAlloc(GMEM_MOVEABLE, sizeof(value));
            if (medium.hGlobal)
            {
                if (void* bytes = ::GlobalLock(medium.hGlobal))
                {
                    std::memcpy(bytes, &value, sizeof(value));
                    ::GlobalUnlock(medium.hGlobal);
                    if (SUCCEEDED(data.SetData(&format, &medium, TRUE)))
                    {
                        return;
                    }
                }
                ::ReleaseStgMedium(&medium);
            }
        }

        void refreshDragWindow(IDataObject& data)
        {
            const auto code = static_cast<CLIPFORMAT>(::RegisterClipboardFormatW(L"DragWindow"));
            FORMATETC format{ code, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM medium{};
            if (!code || FAILED(data.GetData(&format, &medium)))
            {
                return;
            }
            const std::unique_ptr<STGMEDIUM, decltype(&::ReleaseStgMedium)> release{ &medium, &::ReleaseStgMedium };
            if (medium.tymed != TYMED_HGLOBAL || ::GlobalSize(medium.hGlobal) < sizeof(DWORD))
            {
                return;
            }
            if (const void* bytes = ::GlobalLock(medium.hGlobal))
            {
                // DragWindow carries a DWORD even in a 64-bit process.
                const HWND image = static_cast<HWND>(ULongToHandle(*static_cast<const DWORD*>(bytes)));
                ::GlobalUnlock(medium.hGlobal);
                wchar_t name[64]{};
                if (::GetClassNameW(image, name, static_cast<int>(std::size(name)))
                    && std::wstring_view{ name } == L"SysDragImage")
                {
                    constexpr UINT k_ddwmUpdateWindow = WM_USER + 3;
                    ::PostMessageW(image, k_ddwmUpdateWindow, 0, 0);
                }
            }
        }

        [[nodiscard]] std::vector<std::filesystem::path> filePaths(IDataObject* data)
        {
            FORMATETC format{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM medium{};
            if (FAILED(data->GetData(&format, &medium)))
            {
                return {};
            }
            const std::unique_ptr<STGMEDIUM, decltype(&::ReleaseStgMedium)> release{ &medium, &::ReleaseStgMedium };
            const auto drop = static_cast<HDROP>(medium.hGlobal);
            const UINT count = ::DragQueryFileW(drop, 0xffffffff, nullptr, 0);
            std::vector<std::filesystem::path> paths;
            for (UINT i = 0; i < count; ++i)
            {
                const UINT length = ::DragQueryFileW(drop, i, nullptr, 0);
                std::wstring name(length + 1, L'\0');
                if (!length || ::DragQueryFileW(drop, i, name.data(), length + 1) != length)
                {
                    return {};
                }
                name.resize(length);
                paths.emplace_back(std::move(name));
            }
            return paths;
        }
    }

    class FormWindow::FileDropTarget final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IDropTarget>
    {
    public:
        FormWindow* window{};
        [[nodiscard]] bool dropping() const
        {
            return m_drag.phase == FileDragPhase::Drop && !m_drag.files.empty();
        }
        HRESULT STDMETHODCALLTYPE DragEnter(IDataObject*, DWORD, POINTL, DWORD*) override;
        HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD*) override;
        HRESULT STDMETHODCALLTYPE DragLeave() override;
        HRESULT STDMETHODCALLTYPE Drop(IDataObject*, DWORD, POINTL, DWORD*) override;
    private:
        HRESULT visit(FileDragPhase, DWORD, POINTL, DWORD*);
        bool describeDrop(DWORD effect);
        void clearDrag();
    private:
        ComPtr<IDropTargetHelper> m_helper{};
        ComPtr<IDataObject> m_data{};
        DROPDESCRIPTION m_description{ DROPIMAGE_INVALID };
        FileDragEvent m_drag{};
    };

    HRESULT FormWindow::FileDropTarget::DragEnter(IDataObject* data, const DWORD keys,
        const POINTL position, DWORD* effect)
    {
        try
        {
            const FileDragEvent* source = data == s_dragSource.data ? s_dragSource.event : nullptr;
            m_drag.files = source ? source->files : filePaths(data);
            m_drag.local = source != nullptr;
            m_drag.ask = source ? source->ask : (keys & MK_RBUTTON) != 0;
            m_drag.canCopy = (*effect & DROPEFFECT_COPY) != 0;
            m_drag.canMove = (*effect & DROPEFFECT_MOVE) != 0;
            if (source && !source->image.empty())
            {
                m_drag.image = source->image;
                m_drag.hotspot = source->hotspot;
            }
            else if (window && !m_drag.files.empty() && SUCCEEDED(::CoCreateInstance(CLSID_DragDropHelper,
                nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_helper))))
            {
                m_data = data;
            }
            const HRESULT result = visit(FileDragPhase::Over, keys, position, effect);
            if (m_helper && window && SUCCEEDED(result))
            {
                describeDrop(*effect);
                POINT point{ position.x, position.y };
                if (FAILED(m_helper->DragEnter(window->handle(), data, &point, *effect)))
                {
                    m_helper.Reset();
                    describeDrop(DROPEFFECT_NONE);
                    return visit(FileDragPhase::Over, keys, position, effect);
                }
            }
            return result;
        }
        catch (...)
        {
            *effect = DROPEFFECT_NONE;
            return E_FAIL;
        }
    }

    HRESULT FormWindow::FileDropTarget::visit(const FileDragPhase phase, const DWORD keys,
        const POINTL position, DWORD* effect)
    {
        *effect = DROPEFFECT_NONE;
        if (!window || m_drag.files.empty())
        {
            return S_OK;
        }
        try
        {
            POINT point{ position.x, position.y };
            ::ScreenToClient(window->handle(), &point);
            const IntPoint client{ static_cast<int>(point.x), static_cast<int>(point.y) };
            m_drag.position = window->toSurface(client).toFloat();
            m_drag.modifiers = {
                .shift = (keys & MK_SHIFT) != 0,
                .ctrl = (keys & MK_CONTROL) != 0,
                .alt = (keys & MK_ALT) != 0
            };
            m_drag.phase = phase;
            m_drag.nativeHint.reset();
            if (phase == FileDragPhase::Over && m_helper)
            {
                m_drag.nativeHint.emplace();
            }
            window->m_form.wnd_fileDrag(m_drag);
            if (m_drag.action == FileDropAction::Move)
            {
                *effect = DROPEFFECT_MOVE;
            }
            else if (m_drag.action == FileDropAction::Copy)
            {
                *effect = DROPEFFECT_COPY;
            }
            return S_OK;
        }
        catch (...)
        {
            return E_FAIL;
        }
    }

    bool FormWindow::FileDropTarget::describeDrop(const DWORD effect)
    {
        DROPDESCRIPTION description{ DROPIMAGE_INVALID };
        const std::optional<std::wstring>& hint = m_drag.nativeHint;
        if (effect && hint && !hint->empty() && hint->size() < std::size(description.szInsert))
        {
            description.type = m_drag.ask ? DROPIMAGE_LABEL
                : effect == DROPEFFECT_MOVE ? DROPIMAGE_MOVE : DROPIMAGE_COPY;
            // Keep file names out of the format string. A name can contain a literal %1.
            ::wcscpy_s(description.szMessage, L"%1");
            ::wcscpy_s(description.szInsert, hint->c_str());
        }
        if (description.type != m_description.type
            || std::wcscmp(description.szInsert, m_description.szInsert) != 0)
        {
            setDropData(*m_data.Get(), L"DropDescription", description);
            m_description = description;
            return true;
        }
        return false;
    }

    void FormWindow::FileDropTarget::clearDrag()
    {
        if (m_data)
        {
            describeDrop(DROPEFFECT_NONE);
            m_data.Reset();
        }
        m_helper.Reset();
        m_drag = {};
    }

    HRESULT FormWindow::FileDropTarget::DragOver(const DWORD keys, const POINTL position, DWORD* effect)
    {
        const HRESULT result = visit(FileDragPhase::Over, keys, position, effect);
        if (m_helper)
        {
            const bool changed = describeDrop(*effect);
            POINT point{ position.x, position.y };
            m_helper->DragOver(&point, *effect);
            if (changed)
            {
                refreshDragWindow(*m_data.Get());
            }
        }
        return result;
    }

    HRESULT FormWindow::FileDropTarget::DragLeave()
    {
        DWORD ignored{};
        const HRESULT result = visit(FileDragPhase::Leave, 0, {}, &ignored);
        if (m_helper)
        {
            m_helper->DragLeave();
        }
        clearDrag();
        return result;
    }

    HRESULT FormWindow::FileDropTarget::Drop(IDataObject* data, const DWORD keys, const POINTL position,
        DWORD* effect)
    {
        if (m_helper)
        {
            // A menu or confirmation can take over the pointer inside the drop handler.
            m_helper->Show(FALSE);
        }
        const HRESULT result = visit(FileDragPhase::Drop, keys, position, effect);
        if (m_helper)
        {
            POINT point{ position.x, position.y };
            m_helper->Drop(data, &point, *effect);
        }
        if (*effect == DROPEFFECT_MOVE)
        {
            // The target moved the originals. The source has no deletion left to perform.
            *effect = DROPEFFECT_NONE;
            setDropData(*data, L"Performed DropEffect", *effect);
        }
        clearDrag();
        return result;
    }

    bool FormWindow::handlingFileDrop() const
    {
        return m_fileTarget && m_fileTarget->dropping();
    }

    void FormWindow::enableFileDrops()
    {
        if (!m_fileTarget)
        {
            auto target = Make<FileDropTarget>();
            if (target && SUCCEEDED(::RegisterDragDrop(handle(), target.Get())))
            {
                target->window = this;
                m_fileTarget = target.Detach();
            }
        }
    }

    void FormWindow::revokeFileDrops()
    {
        if (FileDropTarget* target = std::exchange(m_fileTarget, nullptr))
        {
            target->window = nullptr;
            ::RevokeDragDrop(handle());
            target->Release();
        }
    }

    void FormWindow::beginFileDrag(const FileDragEvent& drag, InputStamp)
    {
        const auto data = fileData(drag.files);
        const auto source = Make<FileDragSource>();
        if (data && source && !s_dragSource.data)
        {
            if (::GetCapture() == handle())
            {
                ::ReleaseCapture();
            }
            setDragImage(*data.Get(), drag);
            source->button = drag.ask ? MK_RBUTTON : MK_LBUTTON;
            DWORD effect{};
            s_dragSource = { data.Get(), &drag };
            const DWORD effects = (drag.canCopy ? DROPEFFECT_COPY : 0) | (drag.canMove ? DROPEFFECT_MOVE : 0);
            ::SHDoDragDrop(handle(), data.Get(), source.Get(), effects, &effect);
            s_dragSource = {};
        }
    }
}
