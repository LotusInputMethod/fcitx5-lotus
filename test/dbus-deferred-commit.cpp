// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file dbus-deferred-commit.cpp
 * @brief The dbus frontend receives commits deferred out of the key event, batched and in order.
 *
 * GTK4 on Wayland attaches a commit produced while the uinput replacement consumes its anchor
 * backspace to that consumed key and drops it (#441, #286), so the addon hands commits to the
 * event loop instead.
 */
#include "engine-fixture.h"
#include "kb-socket-listener.h"

#include <cstddef>
#include <ctime>
#include <fcitx-utils/event.h>
#include <memory>
#include <string>
#include <vector>

namespace {

    // Drives one "a" then "s" Telex replacement through the kb_socket transport and replays the
    // echoed backspaces, so the last echo runs finishReplacement().
    std::unique_ptr<TestInputContext> runReplacement(TestInstance& testInstance, fcitx::LotusEngine& engine, KbSocketListener& listener, const char* frontendName) {
        auto context = std::make_unique<TestInputContext>(&testInstance.instance);
        context->setFrontendName(frontendName);
        context->focusIn();
        fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");
        fcitx::InputContextEvent focus(context.get(), fcitx::EventType::InputContextFocusIn);
        engine.activate(entry, focus);
        context->resetPreeditUpdateCount();

        if (!sendKey(engine, entry, *context, FcitxKey_a, false, "plain letters before the trigger must echo to the app") ||
            !sendKey(engine, entry, *context, FcitxKey_s, true, "the trigger key must be swallowed to start the replacement"))
            return nullptr;
        KbMsg msg{};
        if (!listener.receiveBackspace(msg, "the Telex replacement request did not arrive"))
            return nullptr;
        for (size_t i = 0; i < msg.count; ++i) {
            if (!sendKey(engine, entry, *context, FcitxKey_BackSpace, false, "the burst backspace must echo to the app so it deletes the old word"))
                return nullptr;
        }
        if (!sendKey(engine, entry, *context, FcitxKey_Pause, true, "the anchor must be swallowed to finish the replacement"))
            return nullptr;
        return context;
    }

} // namespace

int main() {
    configureTestPaths("fcitx5-lotus-dbus-deferred-commit");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Uinput (Super Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    engine.setConfig(config);
    if (engine.config().mode.value() != fcitx::LotusMode::SuperSmooth || engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
        reportFailure("configure SuperSmooth/Telex", "mode=SuperSmooth, input method=Telex", "configured mode or input method differs",
                      "the test cannot exercise SuperSmooth Telex behavior");
        return 1;
    }

    KbSocketListener listener;
    if (!listener.valid())
        return 1;

    // Phase 0: a character typed while the previous commit is still deferred must wait for it instead of being
    // forwarded to the application, which used to reorder the word ("tooi" became "tiô").
    fcitx::InputMethodEntry entry("lotus", "Lotus", "vi", "lotus");
    auto                    pendingContext = runReplacement(testInstance, engine, listener, "dbus");
    if (pendingContext == nullptr)
        return 1;
    if (!sendKey(engine, entry, *pendingContext, FcitxKey_i, true, "a key typed while the commit is deferred must be swallowed and buffered"))
        return 1;
    if (!pendingContext->commits().empty() || !pendingContext->forwarded().empty()) {
        reportFailure("wait for the deferred commit", "no commit and no forwarded key while the commit is queued",
                      "commits=" + std::to_string(pendingContext->commits().size()) + ", forwarded=" + std::to_string(pendingContext->forwarded().size()),
                      "a character typed before the deferred commit must be buffered, not delivered first");
        return 1;
    }

    // Phase A: a dbus frontend must not receive the commit inside the consumed anchor-backspace event.
    auto dbusContext = runReplacement(testInstance, engine, listener, "dbus");
    if (dbusContext == nullptr)
        return 1;
    if (!dbusContext->commits().empty()) {
        reportFailure("commits deferred out of the key event", "no commit while the anchor backspace is consumed", "commits=" + std::to_string(dbusContext->commits().size()),
                      "a dbus frontend loses the text attached to the consumed backspace");
        return 1;
    }
    pumpEventLoop(testInstance);
    const std::vector<std::string> expected{"á"};
    if (dbusContext->commits() != expected) {
        reportFailure("deferred commit delivered", "one commit of the replaced word", commitList(*dbusContext), "the deferred commit must reach the client after the key event");
        return 1;
    }
    // The buffered character of Phase 0 is replayed right after its commit, so the client sees "ái" as one commit.
    const std::vector<std::string> pendingExpected{"ái"};
    if (pendingContext->commits() != pendingExpected) {
        reportFailure("buffered key replayed after the commit", "one commit \"ái\"", commitList(*pendingContext),
                      "the character typed during the deferred commit was not merged after it");
        return 1;
    }

    // Phase B: every other frontend keeps the synchronous commit.
    auto syncContext = runReplacement(testInstance, engine, listener, "test");
    if (syncContext == nullptr)
        return 1;
    if (syncContext->commits() != expected) {
        reportFailure("synchronous commit kept", "one commit right after the key event", commitList(*syncContext), "frontends other than dbus must keep the immediate commit");
        return 1;
    }

    return checkExitCode("lotus dbus deferred commit: all checks passed");
}
