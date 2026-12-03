/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file lotus-x11-mouse.h
 * @brief XInput2 raw button watcher for X11 sessions that do not use the uinput server.
 */

#ifndef _LOTUS_X11_MOUSE_H_
#define _LOTUS_X11_MOUSE_H_

#include <fcitx-utils/event.h>

#include <functional>
#include <memory>

#include "lotus-x11.h"

namespace fcitx {

    /**
     * @brief Watches XInput2 raw button presses on the root window.
     *
     * The watcher owns its X connection and the fcitx IO source. \c start() fails when XInput2 or
     * the raw button mask is unavailable, so callers keep their previous fallback behavior.
     */
    class LOTUS_EXPORT LotusX11MouseWatcher {
      public:
        using ClickHandler = std::function<void()>;

        LotusX11MouseWatcher() = default;
        ~LotusX11MouseWatcher();

        LotusX11MouseWatcher(const LotusX11MouseWatcher&)            = delete;
        LotusX11MouseWatcher& operator=(const LotusX11MouseWatcher&) = delete;
        LotusX11MouseWatcher(LotusX11MouseWatcher&&)                 = delete;
        LotusX11MouseWatcher& operator=(LotusX11MouseWatcher&&)      = delete;

        /**
         * @brief Connects to X11 and subscribes to raw button presses.
         * @param eventLoop Loop that owns the IO source.
         * @param onClick Callback invoked on the event-loop thread for every raw button press.
         * @return True when the watcher is active.
         */
        bool start(EventLoop& eventLoop, ClickHandler onClick);

        /**
         * @brief Drops the IO source and disconnects from X11.
         */
        void stop();

      private:
        void                           drainEvents();

        XcbConnectionPtr               connection_;
        std::unique_ptr<EventSourceIO> source_;
        ClickHandler                   onClick_;
    };

} // namespace fcitx

#endif // _LOTUS_X11_MOUSE_H_
