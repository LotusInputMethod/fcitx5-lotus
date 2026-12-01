// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file smooth-buffered-key-replay.cpp
 * @brief A key typed mid-replacement is buffered and replayed afterwards as its own replacement.
 */
#include "engine-fixture.h"
#include "kb-socket-listener.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

int main() {
    configureTestPaths("fcitx5-lotus-smooth-buffered-key-replay");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Uinput (Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    engine.setConfig(config);
    if (engine.config().mode.value() != fcitx::LotusMode::Smooth || engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
        reportFailure("configure Smooth/Telex", "mode=Smooth, input method=Telex", "configured mode or input method differs",
                      "the replay test cannot exercise Smooth Telex behavior");
        return 1;
    }

    KbSocketListener listener;
    if (!listener.valid())
        return 1;
    auto context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->focusIn();
    fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");
    fcitx::InputContextEvent focus(context.get(), fcitx::EventType::InputContextFocusIn);
    engine.activate(entry, focus);
    context->resetPreeditUpdateCount();

    // Telex a, s changes the real Bamboo preedit a -> á. Smooth mode replaces
    // the old character through the kbSocket transport.
    if (!sendKey(engine, entry, *context, FcitxKey_a, false, "plain letters before the trigger must echo to the app") ||
        !sendKey(engine, entry, *context, FcitxKey_s, true, "the trigger key must be swallowed to start the replacement"))
        return 1;
    KbMsg msg{};
    if (!listener.receiveBackspace(msg, "the initial Telex replacement request did not arrive"))
        return 1;

    // Smooth commits the dot anchor at replacement start; the buffered key must not be committed yet.
    const std::vector<std::string> anchorOnly{"\u202F"};
    if (!sendKey(engine, entry, *context, FcitxKey_x, true, "the buffered key must be swallowed while the replacement runs"))
        return 1;
    if (context->commits() != anchorOnly) {
        reportFailure("buffer key x before deletion completes", "commits=['\\u202F'] only", commitList(*context),
                      "buffered key x was emitted before the first replacement completed");
        return 1;
    }
    for (size_t i = 0; i < msg.count; ++i) {
        if (!sendKey(engine, entry, *context, FcitxKey_BackSpace, false, "the burst backspace must echo to the app so it deletes the old word"))
            return 1;
    }
    if (!sendKey(engine, entry, *context, FcitxKey_Pause, true, "the anchor must be swallowed to finish the replacement"))
        return 1;

    KbMsg replay{};
    if (!listener.receiveBackspace(replay, "buffered key was not replayed after deletion", "buffered x replay starts another replacement request within 5000 ms"))
        return 1;
    for (size_t i = 0; i < replay.count; ++i) {
        if (!sendKey(engine, entry, *context, FcitxKey_BackSpace, false, "the replayed replacement's backspaces must echo to the app"))
            return 1;
    }
    if (!sendKey(engine, entry, *context, FcitxKey_Pause, true, "the anchor of the replayed replacement must be swallowed"))
        return 1;

    // The replayed replacement starts before the first final text reaches the client, so the first
    // final commit ("á") and the next Smooth anchor must leave as one commitString.
    const std::vector<std::string> expected{"\u202F", "á\u202F", "ã"};
    if (context->commits() != expected) {
        const auto meaning = "the buffered key replay did not produce the expected final commits; "
                             "first-backspaces=" +
            std::to_string(msg.count) + ", replay-backspaces=" + std::to_string(replay.count);
        reportFailure("verify final replay commits", "commits=['\\u202F']['á\\u202F']['ã']", commitList(*context), meaning);
        return 1;
    }
    return checkExitCode("lotus smooth buffered key replay: all checks passed");
}
