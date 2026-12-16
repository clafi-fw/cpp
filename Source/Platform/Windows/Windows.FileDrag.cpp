module;
#include "Windows.Headers.h"
#include <ole2.h>
#include <ShlObj.h>
#include <shellapi.h>
#include <wrl/implements.h>
module ClaFi.Platform.Windows.FormWindow;

import ClaFi.Platform.Windows.Window;

import ClaFi.Core.Context.FormContext;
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

        thread_local IDataObject* s_dragSource{};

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

        void reportCompletedMove(IDataObject& data)
        {
            // The target moved the originals. The source has no deletion left to perform.
            const auto code = static_cast<CLIPFORMAT>(::RegisterClipboardFormatW(L"Performed DropEffect"));
            if (!code)
            {
                return;
            }
            FORMATETC format{ code, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM medium{};
            medium.tymed = TYMED_HGLOBAL;
            medium.hGlobal = ::GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
            if (medium.hGlobal && FAILED(data.SetData(&format, &medium, TRUE)))
            {
                ::ReleaseStgMedium(&medium);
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
        FileDragEvent m_drag{};
    };

    HRESULT FormWindow::FileDropTarget::DragEnter(IDataObject* data, const DWORD keys,
        const POINTL position, DWORD* effect)
    {
        try
        {
            m_drag.files = filePaths(data);
            m_drag.local = data == s_dragSource;
            m_drag.ask = (keys & MK_RBUTTON) != 0;
            m_drag.canCopy = (*effect & DROPEFFECT_COPY) != 0;
            m_drag.canMove = (*effect & DROPEFFECT_MOVE) != 0;
            return DragOver(keys, position, effect);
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

    HRESULT FormWindow::FileDropTarget::DragOver(const DWORD keys, const POINTL position, DWORD* effect)
    {
        return visit(FileDragPhase::Over, keys, position, effect);
    }

    HRESULT FormWindow::FileDropTarget::DragLeave()
    {
        DWORD ignored{};
        const HRESULT result = visit(FileDragPhase::Leave, 0, {}, &ignored);
        m_drag.files.clear();
        return result;
    }

    HRESULT FormWindow::FileDropTarget::Drop(IDataObject* data, const DWORD keys, const POINTL position,
        DWORD* effect)
    {
        const HRESULT result = visit(FileDragPhase::Drop, keys, position, effect);
        if (*effect == DROPEFFECT_MOVE)
        {
            *effect = DROPEFFECT_NONE;
            reportCompletedMove(*data);
        }
        m_drag.files.clear();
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
        if (data && source && !s_dragSource)
        {
            if (::GetCapture() == handle())
            {
                ::ReleaseCapture();
            }
            source->button = drag.ask ? MK_RBUTTON : MK_LBUTTON;
            DWORD effect{};
            s_dragSource = data.Get();
            const DWORD effects = (drag.canCopy ? DROPEFFECT_COPY : 0) | (drag.canMove ? DROPEFFECT_MOVE : 0);
            ::DoDragDrop(data.Get(), source.Get(), effects, &effect);
            s_dragSource = nullptr;
        }
    }
}
