// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file mode-dot-anchor.cpp
 * @brief Smooth commits the U+202F anchor before the burst; Super Smooth uses the plain burst.
 */
#include "engine-fixture.h"
#include "kb-socket-listener.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

int main() {
    configureTestPaths("fcitx5-lotus-mode-dot-anchor");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);

    KbSocketListener   listener;
    if (!listener.valid()) {
        return 1;
    }

    // "a" then "s" in Telex composes "á", so the engine replaces the single character.
    const auto runMode = [&](const char* mode, bool expectAnchor) {
        const std::string modeName = expectAnchor ? "Smooth" : "SuperSmooth";
        fcitx::RawConfig  config;
        config.setValueByPath("Mode", mode);
        config.setValueByPath("InputMethod", "Telex");
        engine.setConfig(config);
        if (engine.config().mode.value() != (expectAnchor ? fcitx::LotusMode::Smooth : fcitx::LotusMode::SuperSmooth) ||
            engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
            reportFailure("configure " + modeName + "/Telex", "mode=" + modeName + ", input method=Telex", "configured mode or input method differs",
                          "the test cannot exercise " + modeName + " Telex behavior");
            return false;
        }

        auto context = std::make_unique<TestInputContext>(&testInstance.instance);
        context->focusIn();
        fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");
        fcitx::InputContextEvent focus(context.get(), fcitx::EventType::InputContextFocusIn);
        engine.activate(entry, focus);
        context->resetPreeditUpdateCount();

        if (!sendKey(engine, entry, *context, FcitxKey_a, false, "plain letters before the trigger must echo to the app") ||
            !sendKey(engine, entry, *context, FcitxKey_s, true, "the trigger key must be swallowed to start the replacement")) {
            return false;
        }

        KbMsg msg{};
        if (!listener.receive(msg, "the Telex replacement request did not arrive")) {
            return false;
        }
        if (msg.op != KbOp::Backspace || msg.count != (expectAnchor ? 2U : 1U)) {
            reportFailure("receive replacement request", "op=backspace, count=" + std::to_string(expectAnchor ? 2U : 1U),
                          "op=" + std::to_string(static_cast<int>(msg.op)) + ", count=" + std::to_string(msg.count), "Smooth requests one extra deletion for the dot anchor");
            return false;
        }

        const std::vector<std::string>  anchorOnly{"\u202F"};
        const std::vector<std::string>  noCommits{};
        const std::vector<std::string>& expectedStart = expectAnchor ? anchorOnly : noCommits;
        if (context->commits() != expectedStart) {
            reportFailure("anchor commit", expectAnchor ? "commits=['\\u202F']" : "no commit before the burst", commitList(*context),
                          "Smooth mode commits the dot anchor before the burst and Super Smooth must not");
            return false;
        }

        for (size_t i = 0; i < msg.count; ++i) {
            if (!sendKey(engine, entry, *context, FcitxKey_BackSpace, false, "the burst backspace must echo to the app so it deletes the old word")) {
                return false;
            }
        }
        if (!sendKey(engine, entry, *context, FcitxKey_Pause, true, "the anchor must be swallowed to finish the replacement")) {
            return false;
        }

        const std::vector<std::string>  smoothFinal{"\u202F", "á"};
        const std::vector<std::string>  superFinal{"á"};
        const std::vector<std::string>& expectedFinal = expectAnchor ? smoothFinal : superFinal;
        if (context->commits() != expectedFinal) {
            reportFailure("commit on the anchor", expectAnchor ? "commits=['\\u202F']['á']" : "commits=['á']", commitList(*context),
                          "the anchor echo must finish the replacement with the composed word");
            return false;
        }

        if (!sendKey(engine, entry, *context, FcitxKey_Pause, false, "a stray anchor after the replacement is a no-op key and must echo to the app")) {
            return false;
        }
        if (context->commits() != expectedFinal) {
            reportFailure("anchor leak", "commits unchanged", commitList(*context), "the anchor key produced text");
            return false;
        }
        return true;
    };

    if (!runMode("Uinput (Smooth)", true) || !runMode("Uinput (Super Smooth)", false)) {
        return 1;
    }
    return checkExitCode("lotus mode dot anchor: all checks passed");
}
