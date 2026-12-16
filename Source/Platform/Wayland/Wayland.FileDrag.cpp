module;
#include "Wayland.Headers.h"
module ClaFi.Platform.Wayland.Display;

import ClaFi.Platform.Wayland.DataTransfer;
import ClaFi.Platform.Wayland.ShmBuffer;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Wayland
{
    namespace
    {
        constexpr char k_uriList[] = "text/uri-list";
        constexpr std::uint32_t k_copy = WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY;
        constexpr std::uint32_t k_move = WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE;
        constexpr std::uint32_t k_ask = WL_DATA_DEVICE_MANAGER_DND_ACTION_ASK;

        void showDragIcon(wl_surface* surface, ShmBuffers& buffers, const FileDragEvent& drag, const float scale)
        {
            const Graphics::Bitmap& image = drag.image;
            const IntSize size = buffers.size();
            ShmBuffers::Frame* frame = buffers.freeFrame();
            if (!frame)
            {
                return;
            }
            // The compositor takes premultiplied pixels. Tile snapshots have opaque backgrounds.
            constexpr ColorByte k_alpha = 140;
            const auto channel = [](const ColorByte value) {
                return static_cast<ColorByte>((value * k_alpha + 127) / 255);
            };
            Color* destination = static_cast<Color*>(frame->pixels);
            for (int y = 0; y < size.y; ++y)
            {
                const Color* row = image.data() + (y * image.height() / size.y) * image.stride();
                for (int x = 0; x < size.x; ++x)
                {
                    const Color pixel = row[x * image.width() / size.x];
                    *destination = Color{ channel(pixel.red), channel(pixel.green), channel(pixel.blue), k_alpha };
                    ++destination;
                }
            }

            const IntPoint offset = -(drag.hotspot.toFloat() * (1.0f / scale)).toInt();
            if (::wl_surface_get_version(surface) >= WL_SURFACE_OFFSET_SINCE_VERSION)
            {
                ::wl_surface_offset(surface, offset.x, offset.y);
                ::wl_surface_attach(surface, frame->handle, 0, 0);
            }
            else
            {
                ::wl_surface_attach(surface, frame->handle, offset.x, offset.y);
            }
            ::wl_surface_damage(surface, 0, 0, size.x, size.y);
            ::wl_surface_commit(surface);
        }
    }

    void DisplayManager::beginFileDrag(wl_surface* origin, const FileDragEvent& drag, const InputStamp stamp,
        const float scale)
    {
        if (!m_dataDevice || !origin || stamp.empty() || m_dragSource || drag.files.empty())
        {
            return;
        }
        static const wl_data_source_listener k_listener = {
            .target = [](void*, wl_data_source*, const char*) {},
            .send = &DisplayManager::onDragSend,
            .cancelled = &DisplayManager::onDragEnd,
            .dnd_drop_performed = [](void*, wl_data_source*) {},
            .dnd_finished = &DisplayManager::onDragEnd,
            .action = [](void*, wl_data_source*, std::uint32_t) {}
        };
        m_dragFiles = drag.files;
        m_askSource = drag.ask;
        m_dragSource = ::wl_data_device_manager_create_data_source(m_dataDeviceManager);
        ::wl_data_source_add_listener(m_dragSource, &k_listener, this);
        ::wl_data_source_offer(m_dragSource, k_uriList);
        if (::wl_data_source_get_version(m_dragSource) >= WL_DATA_SOURCE_SET_ACTIONS_SINCE_VERSION)
        {
            const std::uint32_t actions = (drag.canCopy ? k_copy : 0) | (drag.canMove ? k_move : 0);
            ::wl_data_source_set_actions(m_dragSource, drag.ask ? actions | k_ask : actions);
        }
        ShmBuffers buffers{ m_shm };
        buffers.useAlphaChannel(true);
        if (m_shm && !drag.image.empty())
        {
            const auto length = [scale](const int pixels) {
                return std::max(1, static_cast<int>(std::lround(pixels / scale)));
            };
            if (buffers.resize({ length(drag.image.width()), length(drag.image.height()) }))
            {
                m_dragIcon = ::wl_compositor_create_surface(m_compositor);
            }
        }
        ::wl_data_device_start_drag(m_dataDevice, m_dragSource, origin, m_dragIcon, stamp.serial);
        if (m_dragIcon)
        {
            // The drag owns the surface role before its first commit. This frame is never reused.
            showDragIcon(m_dragIcon, buffers, drag, scale);
        }
    }

    void DisplayManager::onDragSend(void* data, wl_data_source* source, const char* mime, const std::int32_t fd)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        if (manager.m_dragSource == source && mime && std::string_view{ mime } == k_uriList)
        {
            writeAll(fd, fileUris(Transfer::FileSelection{ manager.m_dragFiles, false }, false));
        }
        ::close(fd);
        if (::wl_data_source_get_version(source) < WL_DATA_SOURCE_DND_FINISHED_SINCE_VERSION)
        {
            onDragEnd(data, source);
        }
    }

    void DisplayManager::onDragEnd(void* data, wl_data_source* source)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        if (source == manager.m_dragSource)
        {
            manager.m_dragFiles.clear();
            manager.m_askSource = false;
            manager.m_dragSource = nullptr;
            if (manager.m_dragIcon)
            {
                ::wl_surface_destroy(std::exchange(manager.m_dragIcon, nullptr));
            }
        }
        ::wl_data_source_destroy(source);
    }

    void DisplayManager::onDragActions(void* data, wl_data_offer* offer, const std::uint32_t actions)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        if (manager.m_dragOffer == offer)
        {
            manager.m_drag.canCopy = (actions & k_copy) != 0;
            manager.m_drag.canMove = (actions & k_move) != 0;
            manager.m_askOffered = (actions & k_ask) != 0;
            manager.visitDrag(manager.m_dragPoint);
            return;
        }
        for (PendingOffer& pending : manager.m_pendingOffers)
        {
            if (pending.offer.seat == offer)
            {
                pending.actions = actions;
                return;
            }
        }
    }

    void DisplayManager::onDragAction(void* data, wl_data_offer* offer, const std::uint32_t action)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        if (manager.m_dragOffer == offer)
        {
            manager.m_dragAction = action;
        }
    }

    void DisplayManager::onDragEnter(void* data, wl_data_device*, const std::uint32_t serial,
        wl_surface* surface, const wl_fixed_t x, const wl_fixed_t y, wl_data_offer* offer)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        if (!offer)
        {
            return;
        }
        manager.m_dragOffer = offer;
        manager.m_dragSerial = serial;
        manager.m_dragAction = 0;
        manager.m_askOffered = false;
        manager.m_drag = {};
        const auto found = std::ranges::find_if(manager.m_pendingOffers, [offer](const PendingOffer& pending) {
            return pending.offer.seat == offer;
        });
        if (found != manager.m_pendingOffers.end())
        {
            if (std::ranges::find(found->mimeTypes, k_uriList) != found->mimeTypes.end())
            {
                manager.m_dragSink = manager.sinkForSurface(surface);
                manager.m_drag.canCopy = (found->actions & k_copy) != 0;
                manager.m_drag.canMove = (found->actions & k_move) != 0;
                manager.m_askOffered = (found->actions & k_ask) != 0;
                // The source and receiver share one thread. Never wait for our own pipe.
                manager.m_drag.local = manager.m_dragSource != nullptr;
                if (manager.m_drag.local)
                {
                    manager.m_drag.files = manager.m_dragFiles;
                    manager.m_drag.ask = manager.m_askSource;
                }
            }
            manager.m_pendingOffers.erase(found);
        }
        manager.visitDrag({ ::wl_fixed_to_int(x), ::wl_fixed_to_int(y) });
    }

    void DisplayManager::visitDrag(const IntPoint point)
    {
        if (!m_dragOffer)
        {
            return;
        }
        m_dragPoint = point;
        m_drag.action = FileDropAction::None;
        if (m_dragSink)
        {
            m_drag.modifiers = keyModifiers();
            m_dragSink->onFileDrag(point, m_drag);
        }
        const bool accept = m_drag.action != FileDropAction::None;
        const std::uint32_t action = accept ? (m_drag.action == FileDropAction::Move ? k_move : k_copy) : 0;
        if (::wl_data_offer_get_version(m_dragOffer) >= WL_DATA_OFFER_SET_ACTIONS_SINCE_VERSION)
        {
            // The compositor can see a modifier change while the source still has keyboard focus.
            const std::uint32_t choices = m_drag.canMove && m_drag.canCopy ? k_copy | k_move : action;
            const bool ask = accept && m_askOffered && m_drag.ask;
            const std::uint32_t allowed = accept ? choices | (m_askOffered ? k_ask : 0) : 0;
            ::wl_data_offer_set_actions(m_dragOffer, ask ? k_ask : allowed, ask ? k_ask : action);
        }
        else
        {
            m_dragAction = action;
        }
        ::wl_data_offer_accept(m_dragOffer, m_dragSerial, accept ? k_uriList : nullptr);
    }

    void DisplayManager::onDragMotion(void* data, wl_data_device*, std::uint32_t, const wl_fixed_t x,
        const wl_fixed_t y)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        manager.visitDrag({ ::wl_fixed_to_int(x), ::wl_fixed_to_int(y) });
    }

    void DisplayManager::onDragLeave(void* data, wl_data_device*)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        if (INativeEventSink* sink = std::exchange(manager.m_dragSink, nullptr))
        {
            manager.m_drag.phase = FileDragPhase::Leave;
            sink->onFileDrag(manager.m_dragPoint, manager.m_drag);
        }
        if (wl_data_offer* offer = std::exchange(manager.m_dragOffer, nullptr))
        {
            ::wl_data_offer_destroy(offer);
        }
        manager.m_drag = {};
    }

    void DisplayManager::onDragDrop(void* data, wl_data_device*)
    {
        auto& manager = *static_cast<DisplayManager*>(data);
        // A conflict dialog can dispatch the leave while the transfer is in progress.
        wl_data_offer* offer = std::exchange(manager.m_dragOffer, nullptr);
        if (!offer)
        {
            return;
        }
        INativeEventSink* sink = std::exchange(manager.m_dragSink, nullptr);
        FileDragEvent event = std::exchange(manager.m_drag, {});
        const std::uint32_t action = manager.m_dragAction;
        const bool canFinish = ::wl_data_offer_get_version(offer) >= WL_DATA_OFFER_FINISH_SINCE_VERSION;
        if (sink)
        {
            const bool accepted = event.action != FileDropAction::None
                && (action == k_move || action == k_copy || action == k_ask);
            if (accepted && !event.local)
            {
                std::error_code error;
                auto files = readFileUris(readOffer(manager, { .seat = offer }, k_uriList, error), false, false);
                if (files)
                {
                    event.files = std::move(files->paths);
                }
            }
            event.phase = accepted && !event.files.empty() ? FileDragPhase::Drop : FileDragPhase::Leave;
            event.ask = action == k_ask || (!canFinish && event.ask);
            if (!event.ask)
            {
                event.modifiers = { .shift = action == k_move, .ctrl = action == k_copy };
            }
            sink->onFileDrag(manager.m_dragPoint, event);
            if (canFinish && event.phase == FileDragPhase::Drop && event.action != FileDropAction::None)
            {
                if (action == k_ask)
                {
                    const std::uint32_t chosen = event.action == FileDropAction::Move ? k_move : k_copy;
                    ::wl_data_offer_set_actions(offer, chosen, chosen);
                }
                ::wl_data_offer_finish(offer);
            }
        }
        ::wl_data_offer_destroy(offer);
        if (!canFinish && event.local && manager.m_dragSource)
        {
            onDragEnd(data, manager.m_dragSource);
        }
    }
}
