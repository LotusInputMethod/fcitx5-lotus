// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file focus-out-no-uinput-clears.cpp
 * @brief A focus bounce without a uinput server must clear the previous word buffer.
 *
 * Without the uinput server there is no mouse watcher. A click arrives as focus-out/focus-in
 * inside the bounce window, and the normal focus-bounce preservation would keep the old word.
 */
#include "engine-fixture.h"
#include "kb-socket-listener.h"

#include <chrono>
#include <memory>
#include <thread>

int main() {
    configureTestPaths("fcitx5-lotus-focus-out-no-uinput-clears");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Uinput (Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    engine.setConfig(config);
    if (engine.config().mode.value() != fcitx::LotusMode::Smooth || engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
        reportFailure("configure Smooth/Telex", "mode=Smooth, input method=Telex", "configured mode or input method differs",
                      "the test cannot exercise Smooth Telex behavior without uinput");
        return 1;
    }

    fcitx::InputMethodEntry entry("lotus", "Lotus", "vi", "lotus");
    KbSocketListener        listener;
    if (!listener.valid())
        return 1;
    auto context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->setFrontendName("dbus");
    gainFocus(engine, entry, *context);

    if (!sendKey(engine, entry, *context, FcitxKey_a, false, "plain letters before the click must echo to the app"))
        return 1;

    // A click after the user stops typing: no key event within the reset-storm window.
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    loseFocus(engine, entry, *context);
    gainFocus(engine, entry, *context);

    // If the old "a" survived, Telex "s" would be accepted as a replacement trigger. After the
    // buffer is cleared, "s" is the first plain letter of a fresh word and must be forwarded.
    if (!sendKey(engine, entry, *context, FcitxKey_s, false, "a fresh word after a click must not reuse the old buffer"))
        return 1;

    return checkExitCode("lotus focus out without uinput clears buffers: all checks passed");
}
