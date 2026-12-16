// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file preedit-lifecycle.cpp
 * @brief Client-preedit lifecycle: compose, commit on focus-out, clean reactivation.
 */

#include "lotus-engine.h"
#include "test-input-context.h"
#include "test-utils.h"

#include <fcitx-utils/utf8.h>
#include <memory>
#include <string>
#include <vector>

int main() {
    configureTestPaths("fcitx5-lotus-preedit-lifecycle");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);

    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Preedit");
    config.setValueByPath("InputMethod", "Telex");
    engine.setConfig(config);
    if (engine.config().mode.value() != fcitx::LotusMode::Preedit || engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
        reportFailure("configure Preedit/Telex", "mode=Preedit, input method=Telex", "configured mode or input method differs",
                      "the lifecycle test cannot exercise client preedit behavior");
        return 1;
    }

    auto context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->setCapabilityFlags(fcitx::CapabilityFlag::Preedit);
    context->focusIn();
    fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");

    fcitx::InputContextEvent in(context.get(), fcitx::EventType::InputContextFocusIn);
    engine.activate(entry, in);
    context->resetPreeditUpdateCount();

    for (auto sym : {FcitxKey_a, FcitxKey_s}) {
        fcitx::KeyEvent event(context.get(), fcitx::Key(sym), false);
        engine.keyEvent(entry, event);
        if (!event.accepted()) {
            reportFailure("type Telex key", "key event accepted", "key " + std::to_string(sym) + " was not accepted", "Lotus did not process the Telex input");
            return 1;
        }
    }

    const auto& clientPreedit = context->inputPanel().clientPreedit();
    const auto& serverPreedit = context->inputPanel().preedit();
    if (clientPreedit.toString() != "á" || !fcitx::utf8::validate(clientPreedit.toString()) || clientPreedit.cursor() != 2 || !context->commits().empty() ||
        !serverPreedit.toString().empty() || context->preeditUpdates() != 2) {
        reportFailure("type a then s in Preedit/Telex", "client preedit=á (valid UTF-8, cursor=2), server preedit empty, commits=0, updatePreedit count=2",
                      "client preedit=" + clientPreedit.toString() + ", cursor=" + std::to_string(clientPreedit.cursor()) + ", server preedit=" + serverPreedit.toString() +
                          ", commits=" + std::to_string(context->commits().size()) + ", updatePreedit count=" + std::to_string(context->preeditUpdates()),
                      "Preedit mode must expose the composed Telex result through client preedit without committing it");
        return 1;
    }

    const std::vector<std::string> expectedCommits{"á"};
    context->focusOut();
    if (context->commits() != expectedCommits) {
        reportFailure("focus out with active client preedit", "commits=[á]",
                      "commit count=" + std::to_string(context->commits().size()) + (context->commits().empty() ? "" : ", first commit=" + context->commits().front()),
                      "Fcitx must commit the active client preedit exactly once when the client does not handle unfocus commits");
        return 1;
    }

    fcitx::InputContextEvent out(context.get(), fcitx::EventType::InputContextFocusOut);
    engine.deactivate(entry, out);
    if (!context->inputPanel().clientPreedit().toString().empty() || context->preeditUpdates() != 3) {
        reportFailure("deactivate on focus out", "client preedit empty, updatePreedit count=3",
                      "client preedit=" + context->inputPanel().clientPreedit().toString() + ", updatePreedit count=" + std::to_string(context->preeditUpdates()),
                      "focus-out deactivation must clear the client preedit with one additional update");
        return 1;
    }

    context->focusIn();
    fcitx::InputContextEvent reactivate(context.get(), fcitx::EventType::InputContextFocusIn);
    engine.activate(entry, reactivate);
    if (!context->inputPanel().clientPreedit().toString().empty() || context->commits() != expectedCommits) {
        reportFailure("reactivate after focus out", "client preedit empty, commits=[á]",
                      "client preedit=" + context->inputPanel().clientPreedit().toString() + ", commit count=" + std::to_string(context->commits().size()),
                      "reactivation must preserve the cleared preedit without committing stale text");
        return 1;
    }

    return checkExitCode("lotus preedit lifecycle: all checks passed");
}
