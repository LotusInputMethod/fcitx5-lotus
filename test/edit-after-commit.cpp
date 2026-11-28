// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file edit-after-commit.cpp
 * @brief Integration test: verifies EditAfterCommit in LotusState (uinput Super Smooth)
 *        across BackSpace reclaim, comma+space breaks, double-space, arrow key
 *        invalidation, and Password capability suppression.
 */

#include "engine-fixture.h"
#include "kb-socket-listener.h"
#include "lotus-engine.h"
#include "test-input-context.h"
#include "utf8.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace {

    using lotus::utf8::decode;
    using lotus::utf8::encode;

    bool completeOneBurst(const KbMsg& msg, fcitx::LotusEngine& engine, const fcitx::InputMethodEntry& entry, TestInputContext& context, std::u32string& text) {
        if (msg.op != KbOp::Backspace || msg.count == 0 || msg.count > text.size()) {
            reportFailure("receive replacement request", "op=backspace, count <= text length",
                          "op=" + std::to_string(static_cast<int>(msg.op)) + ", count=" + std::to_string(msg.count) + ", text length=" + std::to_string(text.size()),
                          "replacement request does not match client buffer");
            return false;
        }
        text.resize(text.size() - msg.count);
        for (size_t i = 0; i < msg.count; ++i) {
            if (!sendKey(engine, entry, context, FcitxKey_BackSpace, false, "injected backspace echo must pass through")) {
                return false;
            }
        }
        return sendKey(engine, entry, context, FcitxKey_Pause, true, "anchor pause must be swallowed to finish replacement");
    }

    bool completeBurst(KbSocketListener& listener, fcitx::LotusEngine& engine, const fcitx::InputMethodEntry& entry, TestInputContext& context, std::u32string& text) {
        KbMsg msg{};
        while (listener.tryReceive(msg)) {
            if (!completeOneBurst(msg, engine, entry, context, text)) {
                return false;
            }
        }
        return true;
    }

    bool pressKey(fcitx::LotusEngine& engine, const fcitx::InputMethodEntry& entry, TestInputContext& context, KbSocketListener& listener, fcitx::KeySym sym,
                  std::u32string& text) {
        const size_t    commitsBefore = context.commits().size();
        fcitx::KeyEvent event(&context, fcitx::Key(sym), false);
        engine.keyEvent(entry, event);

        if (!completeBurst(listener, engine, entry, context, text)) {
            return false;
        }
        for (size_t i = commitsBefore; i < context.commits().size(); ++i) {
            text += decode(context.commits()[i]);
        }
        if (!event.accepted()) {
            if (sym == FcitxKey_BackSpace) {
                if (!text.empty()) {
                    text.pop_back();
                }
            } else {
                const uint32_t cp = fcitx::Key::keySymToUnicode(sym);
                if (cp != 0U) {
                    text.push_back(static_cast<char32_t>(cp));
                }
            }
        }
        return true;
    }

    bool typeAscii(fcitx::LotusEngine& engine, const fcitx::InputMethodEntry& entry, TestInputContext& context, KbSocketListener& listener, std::string_view keys,
                   std::u32string& text) {
        return std::ranges::all_of(keys,
                                   [&](const char ch) { return pressKey(engine, entry, context, listener, static_cast<fcitx::KeySym>(static_cast<unsigned char>(ch)), text); });
    }

    std::unique_ptr<TestInputContext> makeFocusedContext(fcitx::Instance* instance, fcitx::LotusEngine& engine, const fcitx::InputMethodEntry& entry,
                                                         fcitx::CapabilityFlags caps = fcitx::CapabilityFlags{}) {
        auto ctx = std::make_unique<TestInputContext>(instance);
        ctx->setCapabilityFlags(caps);
        ctx->focusIn();
        fcitx::InputContextEvent focusEvent(ctx.get(), fcitx::EventType::InputContextFocusIn);
        engine.activate(entry, focusEvent);
        return ctx;
    }

    void checkText(std::string_view step, std::u32string_view expected, std::u32string_view actual, std::string_view meaning) {
        if (expected == actual) {
            return;
        }
        reportFailure(step, encode(expected), encode(actual), meaning);
    }

} // namespace

int main() {
    configureTestPaths("fcitx5-lotus-edit-after-commit");
    TestInstance       testInstance;
    fcitx::LotusEngine engine(&testInstance.instance);
    KbSocketListener   listener;
    if (!listener.valid()) {
        return 1;
    }

    const fcitx::InputMethodEntry entry("lotus", "Lotus", "vi", "lotus");

    fcitx::RawConfig              config;
    config.setValueByPath("Mode", "Uinput (Super Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    config.setValueByPath("DefaultBackspaceInterval", "1");
    config.setValueByPath("EnableMacro", "False");
    config.setValueByPath("SpellCheck", "False");
    config.setValueByPath("DoubleSpaceToPeriod", "True");
    config.setValueByPath("AutoCapitalizeAfterPunctuation", "False");
    config.setValueByPath("EditAfterCommit", "True");
    engine.setConfig(config);

    // 1. Reclaim committed word after Space and edit tone.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "trofi ", text))
            return 1;
        checkText("step1 committed", U"tròi ", text, "typing 'trofi ' must commit 'tròi '");

        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "r", text))
            return 1;
        checkText("step1 edited tone", U"trỏi", text, "BackSpace past Space and typing 'r' must change 'tròi' to 'trỏi'");
    }

    // 2. Multiple break chars (", ") require two BackSpaces before reclaiming word.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a, ", text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "s", text))
            return 1;
        checkText("step2 comma+space", U"á", text, "deleting ', ' must reclaim 'a' so 's' produces 'á'");
    }

    // 3. Arrow key invalidates committed history.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "toi ", text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_Left, text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "s", text))
            return 1;
        checkText("step3 arrow clears", U"tois", text, "pressing Left must clear committed history so BackSpace+s does not alter 'toi'");
    }

    // 4. Password capability suppresses committed history.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry, fcitx::CapabilityFlag::Password);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "toi ", text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "s", text))
            return 1;
        checkText("step4 password ignored", U"tois", text, "Password fields must never store committed words");
    }

    // 5. Double-space to period stays synchronized on BackSpace reclaim.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "chaof  ", text))
            return 1;
        checkText("step5 double-space", U"chào. ", text, "double space must turn into '. '");

        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "s", text))
            return 1;
        checkText("step5 reclaim after double-space", U"cháo", text, "deleting '. ' must reclaim 'chào' so 's' changes tone to 'cháo'");
    }

    return checkExitCode("lotus edit after commit: all checks passed");
}
