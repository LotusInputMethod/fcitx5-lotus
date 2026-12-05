// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file x11-mouse-watcher.cpp
 * @brief XInput2 raw button presses reach the Lotus watcher callback.
 */
#include "test-input-context.h"
#include "lotus-x11-mouse.h"
#include "test-utils.h"

#include <atomic>
#include <cstdlib>

#include <xcb/xcb.h>
#include <xcb/xtest.h>

namespace {

    void pumpMouse(TestInstance& testInstance) {
        auto&      loop      = testInstance.instance.eventLoop();
        const auto exitTimer = loop.addTimeEvent(CLOCK_MONOTONIC, fcitx::now(CLOCK_MONOTONIC) + 200000, 0, [&loop](fcitx::EventSourceTime*, uint64_t) {
            loop.exit();
            return false;
        });
        loop.exec();
    }

} // namespace

int main() {
    if (std::getenv("DISPLAY") == nullptr || std::getenv("LOTUS_X11_MOUSE_TEST") == nullptr) {
        return 0;
    }

    xcb_connection_t* conn = xcb_connect(nullptr, nullptr);
    if (conn == nullptr || xcb_connection_has_error(conn) != 0) {
        if (conn != nullptr) {
            xcb_disconnect(conn);
        }
        reportFailure("connect to Xvfb", "a usable DISPLAY", "xcb_connect failed", "the watcher test needs an X server");
        return 1;
    }
    const xcb_screen_t* screen = xcb_setup_roots_iterator(xcb_get_setup(conn)).data;
    if (screen == nullptr) {
        xcb_disconnect(conn);
        reportFailure("find the X root window", "a root window", "null screen", "the watcher test needs a root window");
        return 1;
    }

    TestInstance                testInstance;
    std::atomic<int>            clicks{0};
    fcitx::LotusX11MouseWatcher watcher;
    if (!watcher.start(testInstance.instance.eventLoop(), [&clicks] { clicks.fetch_add(1, std::memory_order_relaxed); })) {
        xcb_disconnect(conn);
        reportFailure("start the XInput2 watcher", "watcher active", "start() failed", "Xvfb must provide XInput2 raw button events");
        return 1;
    }
    check("no click before input", clicks.load(std::memory_order_relaxed) == 0);

    xcb_test_fake_input(conn, XCB_BUTTON_PRESS, 1, XCB_CURRENT_TIME, screen->root, 0, 0, 0);
    xcb_flush(conn);
    pumpMouse(testInstance);
    check("one raw button press reaches the watcher", clicks.load(std::memory_order_relaxed) == 1);

    xcb_test_fake_input(conn, XCB_BUTTON_RELEASE, 1, XCB_CURRENT_TIME, screen->root, 0, 0, 0);
    xcb_flush(conn);
    watcher.stop();
    xcb_disconnect(conn);
    return checkExitCode("x11 mouse watcher: all checks passed");
}
