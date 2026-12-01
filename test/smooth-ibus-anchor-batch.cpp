// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file smooth-ibus-anchor-batch.cpp
 * @brief Smooth batches the previous replacement and the next anchor into one commit on ibus.
 *
 * #753: when a buffered key starts the next replacement before the previous final text reaches the
 * client, the previous commit and the new U+202F anchor must leave as one commitString. Two nearby
 * commits are collapsed by gnome-shell's text-input-v3 path, so the following backspaces delete the
 * real word.
 */
#include "engine-fixture.h"
#include "kb-socket-listener.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

int main() {
    configureTestPaths("fcitx5-lotus-smooth-ibus-anchor-batch");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Uinput (Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    engine.setConfig(config);
    if (engine.config().mode.value() != fcitx::LotusMode::Smooth || engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
        reportFailure("configure Smooth/Telex", "mode=Smooth, input method=Telex", "configured mode or input method differs", "the test cannot exercise Smooth Telex behavior");
        return 1;
    }

    KbSocketListener listener;
    if (!listener.valid())
        return 1;

    auto context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->setFrontendName("ibus");
    context->focusIn();
    fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");
    fcitx::InputContextEvent focus(context.get(), fcitx::EventType::InputContextFocusIn);
    engine.activate(entry, focus);
    context->resetPreeditUpdateCount();

    if (!sendKey(engine, entry, *context, FcitxKey_t, false, "plain letters before the trigger must echo to the app") ||
        !sendKey(engine, entry, *context, FcitxKey_h, false, "plain letters before the trigger must echo to the app") ||
        !sendKey(engine, entry, *context, FcitxKey_a, false, "plain letters before the trigger must echo to the app") ||
        !sendKey(engine, entry, *context, FcitxKey_a, true, "the second a must start the Telex â replacement"))
        return 1;

    KbMsg first{};
    if (!listener.receiveBackspace(first, "the first Telex replacement request did not arrive"))
        return 1;
    if (first.count != 2) {
        reportFailure("first burst deletes the old a and the anchor", "2 backspaces", "count=" + std::to_string(first.count), "Smooth must account for the extra anchor character");
        return 1;
    }

    if (!sendKey(engine, entry, *context, FcitxKey_f, true, "f typed during the first burst must be buffered"))
        return 1;
    for (size_t i = 0; i < first.count; ++i) {
        if (!sendKey(engine, entry, *context, FcitxKey_BackSpace, false, "the burst backspaces must echo to the app"))
            return 1;
    }
    if (!sendKey(engine, entry, *context, FcitxKey_Pause, true, "the first anchor must be swallowed to finish the replacement"))
        return 1;

    KbMsg second{};
    if (!listener.receiveBackspace(second, "the replayed f did not start the second Telex replacement"))
        return 1;
    if (second.count != 2) {
        reportFailure("second burst deletes â and the anchor", "2 backspaces", "count=" + std::to_string(second.count),
                      "the replay must start a Smooth replacement with one anchor");
        return 1;
    }

    const std::string              anchor = "\u202F";
    const std::vector<std::string> expectedBeforeSecondBurst{anchor, "â" + anchor};
    if (context->commits() != expectedBeforeSecondBurst) {
        reportFailure("batch the previous final text with the next anchor", "commits=[anchor, â+anchor]", commitList(*context),
                      "two separate commits here can be collapsed by the ibus text-input-v3 path");
        return 1;
    }

    for (size_t i = 0; i < second.count; ++i) {
        if (!sendKey(engine, entry, *context, FcitxKey_BackSpace, false, "the second burst backspaces must echo to the app"))
            return 1;
    }
    if (!sendKey(engine, entry, *context, FcitxKey_Pause, true, "the second anchor must be swallowed to finish the replacement"))
        return 1;

    if (context->commits().empty() || context->commits().back() != "ầ") {
        reportFailure("the second replacement commits the final word", "ầ", commitList(*context), "the second replacement must keep the h and commit ầ");
        return 1;
    }

    return checkExitCode("lotus smooth ibus anchor batch: all checks passed");
}
