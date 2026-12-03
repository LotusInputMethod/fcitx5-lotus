// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file edit-after-commit.cpp
 * @brief Integration test: verifies EditAfterCommit in LotusState (uinput Super Smooth)
 *        across BackSpace reclaim, comma+space breaks, multiple words, arrow key
 *        invalidation, and Password capability suppression.
 */

#include "engine-fixture.h"
#include "kb-socket-listener.h"
#include "lotus-engine.h"
#include "test-input-context.h"
#include "utf8.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace {

    using lotus::utf8::decode;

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

    bool pressKey(fcitx::LotusEngine& engine, const fcitx::InputMethodEntry& entry, TestInputContext& context, KbSocketListener& listener, fcitx::KeySym sym, std::u32string& text,
                  fcitx::KeyStates states = fcitx::KeyStates{}) {
        const size_t    commitsBefore = context.commits().size();
        fcitx::KeyEvent event(&context, fcitx::Key(sym, states), false);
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
                                                         fcitx::CapabilityFlags caps = fcitx::CapabilityFlags{}, std::string_view frontend = {}) {
        auto ctx = std::make_unique<TestInputContext>(instance);
        if (!frontend.empty()) {
            ctx->setFrontendName(std::string(frontend));
        }
        ctx->setCapabilityFlags(caps);
        ctx->focusIn();
        fcitx::InputContextEvent focusEvent(ctx.get(), fcitx::EventType::InputContextFocusIn);
        engine.activate(entry, focusEvent);
        return ctx;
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

    // The keyboard socket is simulated. Supply the mouse watcher's liveness separately
    // so this fixture can exercise the feature without requiring libinput or device access.
    std::array<int, 2> mousePair{};
    if (!check("create simulated mouse sockets", socketpair(AF_UNIX, SOCK_SEQPACKET, 0, mousePair.data()) == 0)) {
        return 1;
    }
    const FdGuard mousePeer(mousePair[1]);
    g_mouseSocketFd.store(mousePair[0]);

    const fcitx::InputMethodEntry entry("lotus", "Lotus", "vi", "lotus");

    fcitx::RawConfig              config;
    config.setValueByPath("Mode", "Uinput (Super Smooth)");
    config.setValueByPath("InputMethod", "Telex");
    config.setValueByPath("PreferVirtualKeyboard", "False");
    config.setValueByPath("DefaultBackspaceInterval", "1");
    config.setValueByPath("EnableMacro", "False");
    config.setValueByPath("SpellCheck", "False");
    config.setValueByPath("DoubleSpaceToPeriod", "True");
    config.setValueByPath("AutoCapitalizeAfterPunctuation", "False");
    config.setValueByPath("EditAfterCommit", "True");
    engine.setConfig(config);

    for (const auto separator : {FcitxKey_space, FcitxKey_exclam, FcitxKey_question}) {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_Shift_L, text) || !pressKey(engine, entry, *ctx, listener, FcitxKey_A, text, fcitx::KeyState::Shift) ||
            !pressKey(engine, entry, *ctx, listener, separator, text, fcitx::KeyState::Shift) || !pressKey(engine, entry, *ctx, listener, FcitxKey_Caps_Lock, text) ||
            !pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text) || !typeAscii(engine, entry, *ctx, listener, "s", text)) {
            return 1;
        }
        checkU32("shifted typing and CapsLock preserve the history", text, U"Á");
    }

    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a ", text) || !pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text) ||
            !sendKey(engine, entry, *ctx, FcitxKey_s, true, "editing a reclaimed word starts replacement")) {
            return 1;
        }
        loseFocus(engine, entry, *ctx);
        gainFocus(engine, entry, *ctx);
        if (!completeBurst(listener, engine, entry, *ctx, text) || ctx->commits().empty()) {
            return 1;
        }
        text += decode(ctx->commits().back());
        if (!typeAscii(engine, entry, *ctx, listener, "f", text)) {
            return 1;
        }
        checkU32("focus bounce preserves the reclaimed composition through replacement", text, U"à");
    }

    // 1. Reclaim committed word after Space and edit tone.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "trofi ", text))
            return 1;
        checkU32("step1 committed", text, U"tròi ", "typing 'trofi ' must commit 'tròi '");

        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "r", text))
            return 1;
        checkU32("step1 edited tone", text, U"trỏi", "BackSpace past Space and typing 'r' must change 'tròi' to 'trỏi'");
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
        checkU32("step2 comma+space", text, U"á", "deleting ', ' must reclaim 'a' so 's' produces 'á'");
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
        checkU32("step3 arrow clears", text, U"tois", "pressing Left must clear committed history so BackSpace+s does not alter 'toi'");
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
        checkU32("step4 password ignored", text, U"tois", "Password fields must never store committed words");
    }

    // A completed separator replacement remains editable.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "chaof  ", text))
            return 1;
        checkU32("step5 double-space", text, U"chào. ", "double space must turn into '. '");

        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text))
            return 1;
        if (!typeAscii(engine, entry, *ctx, listener, "s", text))
            return 1;
        checkU32("step5 reclaim after double-space", text, U"cháo");
    }

    // BackSpace crosses the second word and its separator, then reopens the first.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a os ", text)) {
            return 1;
        }
        checkU32("second word replaced before commit", text, U"a ó ");
        for (int i = 0; i < 3; ++i) {
            if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text)) {
                return 1;
            }
        }
        if (!typeAscii(engine, entry, *ctx, listener, "sn ", text)) {
            return 1;
        }
        checkU32("re-edit across multiple words", text, U"án ");
    }

    // A click between the BackSpace and the tone key clears the reclaimed composition.
    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a ", text) || !pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text)) {
            return 1;
        }
        g_mouseClicked.store(true);
        if (!typeAscii(engine, entry, *ctx, listener, "s", text)) {
            return 1;
        }
        checkU32("pointer invalidates reclaimed composition", text, U"as");
    }

    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a ", text)) {
            return 1;
        }
        fcitx::InputContextEvent reset(ctx.get(), fcitx::EventType::InputContextReset);
        engine.reset(entry, reset);
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text) || !typeAscii(engine, entry, *ctx, listener, "s", text)) {
            return 1;
        }
        checkU32("unrelated reset invalidates history", text, U"as");
    }

    {
        config.setValueByPath("Mode", "Uinput (Smooth)");
        engine.setConfig(config);
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a ", text) || !pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text) ||
            !sendKey(engine, entry, *ctx, FcitxKey_s, true, "a reclaimed word can be edited in Smooth") ||
            !check("Smooth marker comes before the backspace burst", !ctx->commits().empty() && decode(ctx->commits().back()) == U"\u202f")) {
            return 1;
        }
        text += decode(ctx->commits().back());
        if (!completeBurst(listener, engine, entry, *ctx, text) || ctx->commits().empty()) {
            return 1;
        }
        text += decode(ctx->commits().back());
        checkU32("Smooth deletes both the old word and the marker", text, U"á");
        config.setValueByPath("Mode", "Uinput (Super Smooth)");
        engine.setConfig(config);
    }

    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a ", text)) {
            return 1;
        }
        FdGuard disconnected(g_mouseSocketFd.exchange(-1));
        if (!pressKey(engine, entry, *ctx, listener, FcitxKey_BackSpace, text) || !typeAscii(engine, entry, *ctx, listener, "s", text)) {
            return 1;
        }
        checkU32("mouse disconnect invalidates history", text, U"as");
        g_mouseSocketFd.store(disconnected.release());
    }

    {
        auto           ctx = makeFocusedContext(&testInstance.instance, engine, entry, fcitx::CapabilityFlags{}, "dbus");
        std::u32string text;
        if (!typeAscii(engine, entry, *ctx, listener, "a", text) || !sendKey(engine, entry, *ctx, FcitxKey_s, true, "the tone key starts replacement") ||
            !completeBurst(listener, engine, entry, *ctx, text)) {
            return 1;
        }
        if (!sendKey(engine, entry, *ctx, fcitx::Key(FcitxKey_space, fcitx::KeyState::Shift), true, "shifted Space is queued while the replacement commit is deferred") ||
            !sendKey(engine, entry, *ctx, FcitxKey_BackSpace, true, "physical Backspace is queued after Space")) {
            return 1;
        }
        const auto forwardedBefore = ctx->forwarded().size();
        pumpEventLoop(testInstance);
        if (!check("one Backspace forwarded after the batch", ctx->forwarded().size() == forwardedBefore + 1 && ctx->forwarded().back().rawKey().sym() == FcitxKey_BackSpace) ||
            !check("replacement and separator committed before the Backspace", !ctx->commits().empty() && ctx->commits().back() == "á ")) {
            return 1;
        }
        // A replacement request proves that replay restored the word. The separate
        // dbus_deferred_commit test covers delivery of the resulting deferred batch.
        KbMsg msg{};
        if (!sendKey(engine, entry, *ctx, FcitxKey_f, true, "edit the word reclaimed by replay") || !listener.receiveBackspace(msg, "editing the reclaimed word starts a burst") ||
            !check("reclaimed word replacement deletes one character", msg.count == 1)) {
            return 1;
        }
    }

    {
        config.setValueByPath("Mode", "Uinput (Smooth)");
        engine.setConfig(config);
        auto ctx = makeFocusedContext(&testInstance.instance, engine, entry);
        if (!sendKey(engine, entry, *ctx, FcitxKey_a, false, "type before disconnecting the keyboard socket") ||
            !check("keyboard connection is still open", engine.kbSender().connected())) {
            return 1;
        }
        listener.disconnect();
        if (!sendKey(engine, entry, *ctx, FcitxKey_s, false, "forward the trigger if the replacement could not be sent") ||
            !sendKey(engine, entry, *ctx, FcitxKey_b, false, "typing continues immediately after the failed send")) {
            return 1;
        }
        check("failed Smooth send commits no marker or replacement", ctx->commits().empty());
    }

    return checkExitCode("lotus edit after commit: all checks passed");
}
