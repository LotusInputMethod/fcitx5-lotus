// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file surrounding-text-capability-flap.cpp
 * @brief Surrounding Text mode must not drop keys when the client flips
 *        CapabilityFlag::SurroundingText off mid-word.
 *
 * fcitx5-gtk re-sends SetCapability before every key based on whether the toolkit answered
 * retrieve-surrounding, so Firefox/GTK briefly report the capability as off between keys of the
 * same syllable. The addon used to forward that key literally, turning "trơ" + "j" into "trơj"
 * instead of "trợ". With a valid surrounding text cache the key must still be composed.
 */
#include "lotus-engine.h"
#include "test-input-context.h"
#include "test-utils.h"

#include <fcitx-utils/utf8.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace {

    struct Typer {
        fcitx::LotusEngine*      engine;
        fcitx::InputMethodEntry* entry;
        TestInputContext*        context;
        std::string              text;

        void                     typeKey(char ch, bool surroundingCapability) {
            // Clients like fcitx5-gtk toggle the flag per key; the surrounding text cache stays valid.
            context->setCapabilityFlags(surroundingCapability ? fcitx::CapabilityFlag::SurroundingText : fcitx::CapabilityFlags{});
            const size_t    commitsBefore = context->commits().size();
            const size_t    deletesBefore = context->deletes().size();

            fcitx::KeyEvent event(context, fcitx::Key(static_cast<fcitx::KeySym>(ch)), false);
            engine->keyEvent(*entry, event);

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
    };

} // namespace

int main() {
    configureTestPaths("fcitx5-lotus-surrounding-text-capability-flap");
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

    const auto runCase = [&](const char* name, const std::string& keys, const std::vector<bool>& capabilityPerKey, const char* want) {
        context->setCapabilityFlags(fcitx::CapabilityFlag::SurroundingText);
        context->surroundingText().setText("", 0, 0);
        context->updateSurroundingText();
        Typer typer{.engine = &engine, .entry = &entry, .context = context.get(), .text = {}};
        for (size_t i = 0; i < keys.size(); ++i) {
            const bool cap = capabilityPerKey.empty() ? true : capabilityPerKey[std::min(i, capabilityPerKey.size() - 1)];
            typer.typeKey(keys[i], cap);
        }
        if (typer.text != want) {
            reportFailure(std::string("capability flap: ") + name, want, typer.text,
                          "a key pressed while SurroundingText capability is temporarily off must still use the valid surrounding text cache");
            return false;
        }
        return true;
    };

    // Repro: "trowj" -> "trợ"; the trigger key "j" arrives with the capability flagged off.
    // Then every key after the first arrives with the capability off while the cache stays valid.
    const bool ok = runCase("trơ + j with capability off on j", "trowj", {true, true, true, true, false}, "trợ") &&
        runCase("capability off for the whole word", "trowj", {false}, "trợ") &&
        runCase("việt with flapping capability", "vieetj", {true, false, true, false, true, false}, "việt");
    if (!ok) {
        return 1;
    }

    // Double space -> ". " must also mirror into the surrounding text cache; otherwise the next
    // word is composed against a desynced document.
    config.setValueByPath("DoubleSpaceToPeriod", "True");
    engine.setConfig(config);
    context->setCapabilityFlags(fcitx::CapabilityFlag::SurroundingText);
    context->surroundingText().setText("", 0, 0);
    context->updateSurroundingText();
    Typer typer{.engine = &engine, .entry = &entry, .context = context.get(), .text = {}};
    for (const char ch : std::string("a  ")) {
        typer.typeKey(ch, true);
    }
    if (typer.text != "a. " || context->surroundingText().text() != "a. " || context->surroundingText().cursor() != 3) {
        reportFailure("double space surrounding cache", "client='a. ', cache='a. ' cursor=3",
                      "client='" + typer.text + "', cache='" + context->surroundingText().text() + "' cursor=" + std::to_string(context->surroundingText().cursor()),
                      "the double-space replacement must be mirrored into the surrounding text cache");
        return 1;
    }

    return checkExitCode("lotus surrounding text capability flap: all checks passed");
}
