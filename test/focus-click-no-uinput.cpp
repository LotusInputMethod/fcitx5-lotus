// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file focus-click-no-uinput.cpp
 * @brief XInput2 raw button click clears the stale word when no uinput server is available.
 */
#include "engine-fixture.h"

#include <cstdlib>
#include <memory>

#include <xcb/xcb.h>
#include <xcb/xtest.h>

namespace {

    void pumpForClick(TestInstance& testInstance) {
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

    configureTestPaths("fcitx5-lotus-focus-click-no-uinput");
    unsetenv("WAYLAND_DISPLAY"); // let the engine select Xtest instead of uinput

    xcb_connection_t* conn = xcb_connect(nullptr, nullptr);
    if (conn == nullptr || xcb_connection_has_error(conn) != 0) {
        if (conn != nullptr) {
            xcb_disconnect(conn);
        }
        reportFailure("connect to Xvfb", "a usable DISPLAY", "xcb_connect failed", "the click test needs an X server");
        return 1;
    }
    const xcb_screen_t* screen = xcb_setup_roots_iterator(xcb_get_setup(conn)).data;
    if (screen == nullptr) {
        xcb_disconnect(conn);
        reportFailure("find the X root window", "a root window", "null screen", "the click test needs a root window");
        return 1;
    }

    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Uinput (Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    engine.setConfig(config);

    fcitx::InputMethodEntry entry("lotus", "Lotus", "vi", "lotus");
    auto                    context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->setFrontendName("dbus");
    gainFocus(engine, entry, *context);

    if (!sendKey(engine, entry, *context, FcitxKey_a, false, "plain letters before the click must echo to the app"))
        return 1;

    xcb_test_fake_input(conn, XCB_BUTTON_PRESS, 1, XCB_CURRENT_TIME, screen->root, 0, 0, 0);
    xcb_flush(conn);
    pumpForClick(testInstance);

    // If the pre-click "a" survived, Telex "s" would be accepted. The raw click must clear it.
    if (!sendKey(engine, entry, *context, FcitxKey_s, false, "a click during focus must clear the old word buffer"))
        return 1;

    xcb_test_fake_input(conn, XCB_BUTTON_RELEASE, 1, XCB_CURRENT_TIME, screen->root, 0, 0, 0);
    xcb_flush(conn);
    xcb_disconnect(conn);
    return checkExitCode("lotus focus click without uinput clears buffers: all checks passed");
}
