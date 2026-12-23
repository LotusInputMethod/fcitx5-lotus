// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file surrounding-text-stale-cache.cpp
 * @brief Surrounding Text mode must keep working when the client does not push a fresh
 *        surroundingText update between keystrokes (slow browser / CPU load).
 *
 * Chromium and Firefox advertise surrounding text support but refresh it asynchronously. The addon
 * used to compute the next word from the stale cached text, so it deleted or committed the wrong
 * range. It must mirror its own edits into fcitx's cache until the client catches up.
 */
#include "lotus-engine.h"
#include "test-input-context.h"
#include "test-utils.h"

#include <fcitx-utils/utf8.h>

#include <algorithm>
#include <memory>
#include <string>

int main() {
    configureTestPaths("fcitx5-lotus-surrounding-text-stale-cache");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    fcitx::RawConfig   config;
    config.setValueByPath("Mode", "Surrounding Text");
    config.setValueByPath("InputMethod", "Telex");
    config.setValueByPath("EnableMacro", "False");
    engine.setConfig(config);
    if (engine.config().mode.value() != fcitx::LotusMode::SurroundingText || engine.config().inputMethod.value() != fcitx::InputMethodId::Telex) {
        reportFailure("configure Surrounding Text/Telex", "mode=SurroundingText, inputMethod=Telex", "configured mode differs", "the test needs Surrounding Text Telex behavior");
        return 1;
    }

    auto context = std::make_unique<TestInputContext>(&testInstance.instance);
    context->setCapabilityFlags(fcitx::CapabilityFlag::SurroundingText);
    context->focusIn();
    fcitx::InputMethodEntry  entry("lotus", "Lotus", "vi", "lotus");
    fcitx::InputContextEvent focus(context.get(), fcitx::EventType::InputContextFocusIn);
    engine.activate(entry, focus);

    // The client advertises support and starts with an empty document, then stops pushing
    // surroundingText updates while the word is typed.
    context->surroundingText().setText("", 0, 0);
    context->updateSurroundingText();

    std::string text;
    for (const char ch : std::string("vieetj")) {
        const size_t    commitsBefore = context->commits().size();
        const size_t    deletesBefore = context->deletes().size();
        fcitx::KeyEvent event(context.get(), fcitx::Key(static_cast<fcitx::KeySym>(ch)), false);
        engine.keyEvent(entry, event);

        for (size_t i = deletesBefore; i < context->deletes().size(); ++i) {
            const auto [offset, size] = context->deletes()[i];
            const size_t length       = fcitx::utf8::length(text);
            const size_t start        = static_cast<size_t>(std::max(0, static_cast<int>(length) + offset));
            const char*  base         = text.c_str();
            const char*  begin        = fcitx::utf8::nextNChar(base, start);
            const char*  end          = fcitx::utf8::nextNChar(begin, size);
            text.erase(static_cast<size_t>(begin - base), static_cast<size_t>(end - begin));
        }
        for (size_t i = commitsBefore; i < context->commits().size(); ++i) {
            text += context->commits()[i];
        }
        if (!event.accepted()) {
            text += ch;
        }
    }

    if (text != "việt") {
        reportFailure("typing with a stale surroundingText cache", "việt", text,
                      "the addon must mirror its own edits into the surrounding-text cache so the next key edits the right range");
        return 1;
    }
    return checkExitCode("lotus surrounding text stale cache: all checks passed");
}
