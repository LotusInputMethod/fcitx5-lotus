// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file non-echo-replacements.cpp
 * @brief Consecutive replacements on a non-echo frontend must all be emitted.
 *
 * Regression: a single-flight transaction opened for a non-echo wlr/X11 replacement returned
 * before any echo completion path, so every later replacement was coalesced and dropped.
 */
#include "engine-fixture.h"

#include <chrono>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <thread>

#include <X11/keysym.h>
#include <xcb/xcb.h>

namespace {

    void syncDisplay(xcb_connection_t* conn) {
        std::unique_ptr<xcb_get_input_focus_reply_t, decltype(&std::free)> reply{xcb_get_input_focus_reply(conn, xcb_get_input_focus(conn), nullptr), &std::free};
    }

    size_t collectKeyPresses(xcb_connection_t* conn, int quietMs, size_t& backspaces, xcb_keycode_t backspaceKey) {
        size_t     count     = 0;
        const auto deadline  = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        auto       lastEvent = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() < deadline) {
            std::unique_ptr<xcb_generic_event_t, decltype(&std::free)> event{xcb_poll_for_event(conn), &std::free};
            if (!event) {
                if (count > 0 && std::chrono::steady_clock::now() - lastEvent > std::chrono::milliseconds(quietMs)) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }
            if (static_cast<uint8_t>(event->response_type & 0x7fU) == XCB_KEY_PRESS) {
                const auto* press = reinterpret_cast<xcb_key_press_event_t*>(event.get());
                ++count;
                if (press->detail == backspaceKey) {
                    ++backspaces;
                }
                lastEvent = std::chrono::steady_clock::now();
            }
        }
        return count;
    }

    xcb_keycode_t findBackspaceKey(xcb_connection_t* conn) {
        const xcb_setup_t*                                                      setup = xcb_get_setup(conn);
        std::unique_ptr<xcb_get_keyboard_mapping_reply_t, decltype(&std::free)> reply{
            xcb_get_keyboard_mapping_reply(conn, xcb_get_keyboard_mapping(conn, setup->min_keycode, static_cast<uint8_t>(setup->max_keycode - setup->min_keycode + 1)), nullptr),
            &std::free};
        if (!reply) {
            return XCB_NO_SYMBOL;
        }
        const auto*                         keysyms = xcb_get_keyboard_mapping_keysyms(reply.get());
        const int                           perKey  = reply->keysyms_per_keycode;
        const std::span<const xcb_keysym_t> keysymsSpan{keysyms, static_cast<size_t>(perKey) * static_cast<size_t>(setup->max_keycode - setup->min_keycode + 1)};
        xcb_keycode_t                       found = XCB_NO_SYMBOL;
        for (uint32_t kc = setup->min_keycode; kc <= setup->max_keycode && found == XCB_NO_SYMBOL; ++kc) {
            for (int level = 0; level < perKey; ++level) {
                if (keysymsSpan[(static_cast<size_t>(kc - setup->min_keycode) * static_cast<size_t>(perKey)) + static_cast<size_t>(level)] == XK_BackSpace) {
                    found = static_cast<xcb_keycode_t>(kc);
                    break;
                }
            }
        }
        return found;
    }

} // namespace

int main() {
    const char* display = std::getenv("DISPLAY");
    if (std::getenv("LOTUS_NON_ECHO_TEST") == nullptr || display == nullptr || *display == '\0') {
        std::printf("skipped: no X display\n");
        return 0;
    }

    xcb_connection_t* conn = xcb_connect(nullptr, nullptr);
    if (conn == nullptr || xcb_connection_has_error(conn) != 0) {
        std::printf("skipped: cannot open the X display\n");
        if (conn != nullptr) {
            xcb_disconnect(conn);
        }
        return 0;
    }
    xcb_screen_iterator_t screens = xcb_setup_roots_iterator(xcb_get_setup(conn));
    if (screens.rem == 0) {
        xcb_disconnect(conn);
        return 0;
    }
    const xcb_window_t window = xcb_generate_id(conn);
    xcb_create_window(conn, XCB_COPY_FROM_PARENT, window, screens.data->root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, XCB_COPY_FROM_PARENT, 0, nullptr);
    xcb_map_window(conn, window);
    const uint32_t mask = XCB_EVENT_MASK_KEY_PRESS;
    xcb_change_window_attributes(conn, window, XCB_CW_EVENT_MASK, &mask);
    xcb_flush(conn);
    syncDisplay(conn);
    xcb_set_input_focus(conn, XCB_INPUT_FOCUS_PARENT, window, XCB_CURRENT_TIME);
    xcb_flush(conn);

    const xcb_keycode_t backspaceKey = findBackspaceKey(conn);
    if (backspaceKey == XCB_NO_SYMBOL) {
        xcb_disconnect(conn);
        return 1;
    }

    configureTestPaths("fcitx5-lotus-non-echo-replacements");
    TestInstance testInstance;
    // configureTestPaths pins WAYLAND_DISPLAY to a bogus name so tests do not reach a live
    // compositor; clear it so the engine treats this as an X11 session and picks the Xtest path.
    setenv("WAYLAND_DISPLAY", "", 1);
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Uinput (Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    config.setValueByPath("PreferVirtualKeyboard", "True");
    engine.setConfig(config);

    auto context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->setFrontendName("wayland_v2");
    context->focusIn();
    fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");
    fcitx::InputContextEvent focus(context.get(), fcitx::EventType::InputContextFocusIn);
    engine.activate(entry, focus);

    const auto typeKey = [&](fcitx::KeySym sym) {
        fcitx::KeyEvent event(context.get(), fcitx::Key(sym), false);
        engine.keyEvent(entry, event);
    };

    // First replacement: "gox" -> "gõ".
    for (const fcitx::KeySym sym : {FcitxKey_g, FcitxKey_o, FcitxKey_x}) {
        typeKey(sym);
    }
    size_t       firstBackspaces = 0;
    const size_t firstEvents     = collectKeyPresses(conn, 300, firstBackspaces, backspaceKey);
    if (firstEvents == 0 || firstBackspaces == 0) {
        reportFailure("first non-echo replacement emitted", "at least one backspace and text key",
                      "events=" + std::to_string(firstEvents) + ", backspaces=" + std::to_string(firstBackspaces), "the non-echo backend did not emit the first replacement");
        xcb_disconnect(conn);
        return 1;
    }

    // Second replacement: "tiengs" -> "tiếng" (or the current composed form). With the
    // transaction stuck after the first burst this replacement was swallowed.
    for (const fcitx::KeySym sym : {FcitxKey_t, FcitxKey_i, FcitxKey_e, FcitxKey_n, FcitxKey_g, FcitxKey_s}) {
        typeKey(sym);
    }
    size_t       secondBackspaces = 0;
    const size_t secondEvents     = collectKeyPresses(conn, 300, secondBackspaces, backspaceKey);
    if (secondEvents == 0 || secondBackspaces == 0) {
        reportFailure("second non-echo replacement emitted", "at least one backspace and text key",
                      "events=" + std::to_string(secondEvents) + ", backspaces=" + std::to_string(secondBackspaces),
                      "a non-echo replacement left the scheduler transaction in flight and swallowed the next one");
        xcb_disconnect(conn);
        return 1;
    }

    xcb_destroy_window(conn, window);
    xcb_disconnect(conn);
    return checkExitCode("lotus non-echo replacements: all checks passed");
}
