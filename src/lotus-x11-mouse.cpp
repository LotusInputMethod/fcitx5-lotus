/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "lotus-x11-mouse.h"

#include <cstdlib>

#include <xcb/xcb.h>
#include <xcb/xinput.h>

namespace fcitx {
    namespace {
        struct XInputVersionReplyDeleter {
            void operator()(xcb_input_xi_query_version_reply_t* reply) const noexcept {
                std::free(reply); // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
            }
        };

        using XInputVersionReplyPtr = std::unique_ptr<xcb_input_xi_query_version_reply_t, XInputVersionReplyDeleter>;

        struct InputMask {
            xcb_input_event_mask_t header;
            uint32_t               bits;
        };
    } // namespace

    LotusX11MouseWatcher::~LotusX11MouseWatcher() {
        stop();
    }

    bool LotusX11MouseWatcher::start(EventLoop& eventLoop, ClickHandler onClick) {
        stop();

        xcb_connection_t* raw = xcb_connect(nullptr, nullptr);
        if (raw == nullptr || xcb_connection_has_error(raw) != 0) {
            if (raw != nullptr) {
                xcb_disconnect(raw);
            }
            return false;
        }
        connection_ = XcbConnectionPtr(raw);

        const XInputVersionReplyPtr version(xcb_input_xi_query_version_reply(connection_.get(), xcb_input_xi_query_version(connection_.get(), 2, 2), nullptr));
        if (!version) {
            stop();
            return false;
        }

        const xcb_screen_t* screen = xcb_setup_roots_iterator(xcb_get_setup(connection_.get())).data;
        if (screen == nullptr) {
            stop();
            return false;
        }

        InputMask mask{};
        mask.header.deviceid           = XCB_INPUT_DEVICE_ALL_MASTER;
        mask.header.mask_len           = 1;
        mask.bits                      = XCB_INPUT_XI_EVENT_MASK_RAW_BUTTON_PRESS;
        const xcb_void_cookie_t cookie = xcb_input_xi_select_events(connection_.get(), screen->root, 1, &mask.header);
        if (xcb_generic_error_t* error = xcb_request_check(connection_.get(), cookie)) {
            std::free(error); // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
            stop();
            return false;
        }
        xcb_flush(connection_.get());

        onClick_     = std::move(onClick);
        const int fd = xcb_get_file_descriptor(connection_.get());
        source_      = eventLoop.addIOEvent(fd, IOEventFlag::In, [this](EventSourceIO*, int, IOEventFlags) {
            drainEvents();
            return true;
        });
        return source_ != nullptr;
    }

    void LotusX11MouseWatcher::stop() {
        source_.reset();
        connection_.reset();
        onClick_ = {};
    }

    void LotusX11MouseWatcher::drainEvents() {
        while (xcb_generic_event_t* event = xcb_poll_for_event(connection_.get())) {
            if ((event->response_type & 0x7fU) == XCB_GE_GENERIC) {
                const auto* generic = reinterpret_cast<xcb_ge_event_t*>(event);
                if (generic->event_type == XCB_INPUT_RAW_BUTTON_PRESS && onClick_) {
                    onClick_();
                }
            }
            std::free(event); // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
        }
        if (xcb_connection_has_error(connection_.get()) != 0) {
            stop();
        }
    }

} // namespace fcitx
