/*
 * SPDX-FileCopyrightText: 2022-2022 CSSlayer <wengxt@gmail.com>
 * SPDX-FileCopyrightText: 2025 Võ Ngô Hoàng Thành <thanhpy2009@gmail.com>
 * SPDX-FileCopyrightText: 2026 Nguyễn Hoàng Kỳ  <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

/**
 * @file lotus-state.h
 * @brief Input context state management for fcitx5-lotus.
 */

#ifndef _FCITX5_LOTUS_STATE_H_
#define _FCITX5_LOTUS_STATE_H_

#include "emoji-entry.h"
#include "key_processor.h"
#include "lotus-injection-scheduler.h"
#include "lotus-key-buffer.h"
#include "common-protocol.h"
#include "lotus-utils.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <fcitx-utils/dbus/bus.h>
#include <fcitx-utils/event.h>
#include <fcitx/inputcontext.h>
#include <memory>

namespace fcitx {
    class LotusEngine;
    class CommonCandidateList;
    class SurroundingText;

    /**
     * @brief Clamps a delay read from the configuration to the supported range.
     * @param value Delay in milliseconds.
     * @return The delay clamped to the supported range.
     */
    int clampDelay(int value);

    /**
     * @brief Whether a code point breaks a word.
     * @param ucs4 Code point to test.
     * @return True when the code point breaks a word.
     */
    bool isWordBreak(uint32_t ucs4);

    /**
     * @brief Per-input-context state for Lotus input method.
     *
     * Manages the input state, buffers, and mode-specific handling for each input context.
     */
    class LotusState final : public InputContextProperty {
      public:
        /**
         * @brief Constructs a new state instance.
         * @param engine Pointer to the Lotus engine.
         * @param ic Pointer to the input context.
         */
        LotusState(LotusEngine* engine, InputContext* ic);

        /**
         * @brief Initializes the bamboo engine for this state.
         */
        void setEngine();

        /**
         * @brief Applies current options to the engine.
         */
        void setOption();

        /**
         * @brief Main key event handler.
         * @param keyEvent The key event to process.
         */
        void keyEvent(KeyEvent& keyEvent);

        /**
         * @brief Resets the input state.
         * @param isFocusOut If true, the reset comes from a focus-out event. Focus-out never commits text: fcitx5 core or the client (CapabilityFlag::ClientUnfocusCommit) owns that commit.
         */
        void reset(bool isFocusOut = false);

        /**
         * @brief Applies the reset that a focus-out deferred in uinput modes (the focus really moved away).
         */
        void flushDeferredFocusOut();

        /**
         * @brief Drops the reset deferred by a focus-out (the focus-out was a bounce).
         */
        void cancelDeferredFocusOut();

        /**
         * @brief Finishes a replacement whose backspace echoes were lost (focus-out mid pump).
         */
        void finishOverdueReplacement();

        /**
         * @brief Finishes a replacement scheduled after the virtual keyboard post-delay.
         * @param token Replacement generation captured when the task was queued.
         */
        void finishScheduledReplacement(uint64_t token);

        /**
         * @brief Commits the current buffer.
         */
        void commitBuffer();

        /**
         * @brief Clears all internal buffers.
         * @param keepSentenceState Keep the sentence state (shouldCapitalize_, isPrevPunctuation_)
         */
        void clearAllBuffers(bool keepSentenceState = false);

        /**
         * @brief Checks if history buffer is empty.
         * @return True if no history.
         */
        [[nodiscard]] bool isEmptyHistory() const;

        /**
         * @brief Reports whether a key event arrived within the given window.
         * @param windowMs Window in milliseconds.
         * @return True when the last key was processed inside the window.
         */
        [[nodiscard]] bool hadRecentKey(int windowMs) const;

        /**
         * @brief Marks a real pointer click seen while a replacement was in flight.
         */
        void markPointerClickDuringReplacement();

        /**
         * @brief Clears the old word history without dropping queued keys or the pending commit.
         */
        void clearWordHistoryForClick();
        friend class EmojiCandidateWord;
        friend class LotusEngine;

      private:
        /// @brief Keyboard backend that delivers the in-flight replacement burst.
        enum class InjectionBackend : std::uint8_t {
            None,               ///< No injected burst; the uinput server drives it
            WlrVirtualKeyboard, ///< zwp_virtual_keyboard_v1 on a wlroots compositor
            X11Test,            ///< Xtest on an X11 session
        };

        /// @brief Ordered stages of an echo-driven replacement on the D-Bus frontend.
        enum class CommitPipelineState : std::uint8_t {
            Idle,           ///< No commit/keys pipeline is in flight
            SendTextCommit, ///< The text commit is queued on the D-Bus connection
            WaitForDbusAck, ///< Waiting for the bus to route the commit before injecting keys
            SendKeyEvents,  ///< The virtual keyboard burst is being injected
        };

        LotusEngine&                          engine_; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
        InputContext&                         ic_;     // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
        std::shared_ptr<lotus::KeyProcessor>  lotusEngine_;
        std::u32string                        oldPreBuffer_;
        bool                                  hasHistory_            = false;
        size_t                                expectedBackspaces_    = 0;
        size_t                                currentBackspaceCount_ = 0;
        bool                                  echoTriggerPending_    = false;                  ///< the injected burst commits on its last echo
        InjectionBackend                      injectionBackend_      = InjectionBackend::None; ///< backend delivering the in-flight burst
        pid_t                                 appHookPid_            = 0;
        uint64_t                              appHookRequestId_      = 0;
        bool                                  appHookPending_        = false; ///< Context-local AppHook replacement, including completion processing
        std::u32string                        pendingCommitString_;
        std::u32string                        commitBatch_;                                       ///< Text of the replacement batch, sent as one commitString
        std::unique_ptr<EventSourceTime>      deferredCommitTimer_;                               ///< Pending dbus commit timer
        std::unique_ptr<EventSourceTime>      mouseClickWatchdog_;                                ///< Commits the preedit a click left behind
        uint32_t                              burstIntervalMs_ = 0;                               ///< Pacing of the in-flight uinput burst, used to re-arm its deadline
        std::u32string                        deferredCommitText_;                                ///< Text waiting for the deferred commit
        bool                                  deferredCommitPending_ = false;                     ///< Timer armed and not fired yet
        bool                                  deferCommits_          = false;                     ///< Route the batch through the deferred timer
        size_t                                pendingEchoBurstCount_ = 0;                         ///< Backspaces waiting for the D-Bus ack
        uint64_t                              pendingEchoBurstToken_ = 0;                         ///< Replacement generation the waiting burst belongs to
        CommitPipelineState                   commitPipeline_        = CommitPipelineState::Idle; ///< Current stage of the D-Bus pipeline
        std::unique_ptr<dbus::Slot>           dbusAckSlot_;                                       ///< Pending D-Bus barrier call
        bool                                  dbusAckPending_ = false;                            ///< Barrier call armed and not answered yet
        std::unique_ptr<EventSourceTime>      commitPipelineKick_;                                ///< Runs the pipeline outside the key event
        int64_t                               burstInjectedAtMs_ = 0;                             ///< Injection time of the in-flight key burst
        int64_t                               lastEchoAtMs_      = 0;                             ///< Arrival time of the previous backspace echo
        int64_t                               echoGapMs_         = 0;                             ///< Largest observed gap between backspace echoes
        LotusAppRuleSetting                   appRuleSetting_;                                    ///< Per-app rule (mode + delay overrides) pushed by the engine
        std::u32string                        emojiBuffer_;
        std::vector<EmojiEntry>               emojiCandidates_;
        KeyBuffer                             bufferedKeys_;       ///< Keystrokes buffered during replacement
        LotusInjectionScheduler               injectionScheduler_; ///< Echo-clocked pacing, deadlines, backoff and coalescing
        bool                                  isPrevSpace_           = false;
        bool                                  isPrevHyphen_          = false;
        bool                                  shouldCapitalize_      = false;
        bool                                  isPrevPunctuation_     = false;
        int64_t                               lastDeactivateTime_    = 0;
        int64_t                               lastKeyTimeMs_         = 0;     ///< Last key event timestamp
        bool                                  clickClearPending_     = false; ///< Clear the old word when the in-flight replacement finishes
        int64_t                               deletionInterruptedAt_ = 0;     ///< when deactivate() cut an in-flight replacement (0 = none)
        bool                                  deferredFocusOut_      = false; ///< uinput focus-out reset waiting for activate()
        bool                                  trackingModifierTap_   = false; ///< Selected modifier held, waiting for consecutive keyup
        bool                                  shiftLeftHeld_         = false; ///< Live Shift_L press state tracked from key events
        bool                                  shiftRightHeld_        = false; ///< Live Shift_R press state tracked from key events
        bool                                  macroSkip_             = false; ///< Macro disabled for the current word
        bool                                  isLibreoffice_         = false;
        int64_t                               replacementDeadlineMs_ = 0; ///< ms by which every injected backspace must be echoed (0 = no replacement in flight)
        int64_t                               replacementEchoGrace_  = 0; ///< deadline grace re-armed on each echo
        uint64_t                              replacementToken_      = 0; ///< invalidates a queued virtual-keyboard completion
        std::chrono::steady_clock::time_point lastCommitTime_;

        /**
         * @brief Performs a reset without the uinput focus-out deferral.
         * @param isFocusOut True when the reset comes from a focus-out event. Only cleans up composition state; it never commits text.
         */
        void resetNow(bool isFocusOut);

        /**
         * @brief Whether the uinput server can be skipped because the compositor takes the virtual keyboard.
         * @return True when the option is enabled and the compositor provides zwp_virtual_keyboard_v1.
         */
        [[nodiscard]] bool vkUsable() const;

        /**
         * @brief Whether the X server can take the injected keys through Xtest.
         * @return True on an X11 session whose server provides the Xtest extension.
         */
        [[nodiscard]] bool x11Usable() const;

        /**
         * @brief Whether the apphook can take the injected keys through hook.
         * @return True on an application that have apphook loaded and usable.
         */
        [[nodiscard]] bool ahUsable() const;

        /**
         * @brief Whether any backend other than the uinput server can deliver a replacement.
         * @return True when the option is enabled and the wlroots virtual keyboard or Xtest is usable.
         */
        [[nodiscard]] bool injectionUsable() const;

        /**
         * @brief Sets up uinput device.
         * @return True when a usable keyboard socket is held.
         */
        bool setupUinput();

        /**
         * @brief Sends a keyboard request to the uinput server (reconnect on failure).
         * @param op Operation to request.
         * @param count Number of backspaces or characters to select.
         * @param preDelay Delay in milliseconds before executing the keyboard operation.
         * @param interval Delay in milliseconds between consecutive injected keys.
         * @param postDelay Delay in milliseconds after completing the keyboard operation.
         */
        void sendKbMsg(KbOp op, size_t count, uint32_t preDelay, uint32_t interval, uint32_t postDelay);

        /**
         * @brief Sends backspace key events via uinput.
         * @param count Number of backspaces to send.
         * @param preDelay Delay in milliseconds before executing the keyboard operation.
         * @param interval Delay in milliseconds between consecutive injected keys.
         * @param postDelay Delay in milliseconds after completing the keyboard operation.
         */
        void sendBackspaceUinput(size_t count, uint32_t preDelay, uint32_t interval, uint32_t postDelay);

        /**
         * @brief Sends Cancel to drop the keys still pending from the in-flight replacement.
         */
        void cancelPendingUinput();

        /**
         * @brief Discards replacement and commit state when a shared context changes applications.
         */
        void discardForAppChange();

        /**
         * @brief Arms the watchdog that drops a preedit left alive by a click.
         */
        void armMouseClickWatchdog();

        /**
         * @brief Drops the click watchdog, e.g. because the client reset the context itself.
         */
        void cancelMouseClickWatchdog();

        /**
         * @brief Re-arms the echo deadline of the in-flight burst after a focus bounce.
         */
        void rearmReplacementDeadline();

        /// @brief Formats the backend, generation and echo counts for an in-flight replacement.
        [[nodiscard]] std::string replacementProgress() const;

        /**
         * @brief Emits the echo-driven burst through the backend that was selected for it.
         * @param count Number of BackSpace events.
         * @return True when the backend accepted the burst.
         */
        bool injectEchoBurst(size_t count);

        /**
         * @brief Runs a task after the delay on the worker of the selected backend.
         * @param delayMs Delay in milliseconds.
         * @param task Task to run on that worker thread.
         */
        void scheduleAfterInjection(int delayMs, std::function<void()> task);

        /**
         * @brief Handles the pre-dispatch guards of a key event (engine presence, shift in
         * preedit mode, modifier taps and key releases).
         * @param keyEvent The key event to inspect.
         * @return True when the event must not be processed any further.
         */
        bool handleKeyEventGuards(KeyEvent& keyEvent);

        /**
         * @brief Reconnects to the uinput server when the client socket is not open.
         */
        void ensureUinputConnection();

        /**
         * @brief Records the size of an injected burst for the echo clock.
         * @param count Number of key events sent.
         * @param delayMs Configured delay before the backend actually sends the burst.
         */
        void recordInjectionSend(size_t count, int64_t delayMs = 0);

        /**
         * @brief Finishes an in-flight replacement once every echoed backspace arrived.
         */
        void completePendingReplacement();

        /**
         * @brief Applies auto-capitalization state to the pressed key.
         * @param keyEvent The key event, which may be rewritten with an upper case key.
         * @param currentSym The current key symbol, replaced by its upper case variant.
         */
        void applyAutoCapitalize(KeyEvent& keyEvent, KeySym& currentSym);

        /**
         * @brief Handles keys received while a replacement is still deleting text.
         * @param keyEvent The key event.
         * @param currentSym The current key symbol.
         * @return True when the event was consumed.
         */
        bool handleKeyWhileDeleting(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Handles the double space to period shortcut.
         * @param keyEvent The key event.
         * @param currentSym The current key symbol.
         * @return True when the shortcut fired and the event was consumed.
         */
        bool handleDoubleSpaceToPeriod(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Handles the double hyphen to em-dash shortcut.
         * @param keyEvent The key event.
         * @param currentSym The current key symbol.
         * @return True when the shortcut fired and the event was consumed.
         */
        bool handleDoubleHyphenToEmDash(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Dispatches the key event to the handler of the active mode.
         * @param keyEvent The key event.
         * @param currentSym The current key symbol.
         */
        void handleActiveMode(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Handles key events in preedit mode.
         * @param keyEvent The key event to process.
         * @param currentSym Current key symbol.
         */
        void handlePreeditMode(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Updates emoji page status in candidate list.
         * @param commonList The candidate list to update.
         */
        void updateEmojiPageStatus(CommonCandidateList* commonList);

        /**
         * @brief Handles key events in emoji mode.
         * @param keyEvent The key event to process.
         */
        void handleEmojiMode(KeyEvent& keyEvent);

        /**
         * @brief Updates preedit display for emoji mode.
         */
        void updateEmojiPreedit();

        /**
         * @brief Handles key press in uinput mode.
         * @param event The key event.
         * @param currentSym Current key symbol.
         * @return True if event was handled.
         */
        bool handleUInputKeyPress(KeyEvent& event, KeySym currentSym);

        /**
         * @brief Completes an in-flight replacement after all echoed events arrived.
         *
         * Shared tail of the BackSpace and Shift+Left echo handlers: waits for the
         * app to settle, commits the pending replacement string, resets the
         * replacement state, swallows the final echo and replays buffered keys.
         *
         * @param event The key event of the final echoed key.
         */
        void finishReplacement(KeyEvent& event);
        /**
         * @brief Commits the pending replacement without touching the key event.
         */
        void finishReplacementNow();
        /** @brief Aborts an apphook replacement whose delivery cannot be determined. */
        void abortUncertainAppHookReplacement();

        /**
         * @brief Computes the pre-delay needed before virtual keyboard injection to let pending commits land.
         * @param commitMs Configured commit interval in milliseconds.
         * @return Delay in milliseconds (0 when no pending commit needs waiting).
         */
        [[nodiscard]] uint32_t computeCommitPreDelay(int commitMs) const;

        /**
         * @brief Reports whether an echo frontend (dbus/x11/xim/fcitx4) committed recently enough that a
         *        forwarded key could overtake the commit on the way to the client.
         * @return True while subsequent printable keys should share the commit channel.
         */
        [[nodiscard]] bool isRecentEchoCommit() const;

        /**
         * @brief Delivers direct non-replacement text when keyEvent.forward() cannot be relied upon.
         * @param text Unicode text to commit or inject.
         */
        void commitOrInjectText(std::u32string_view text);

        /**
         * @brief Performs text replacement via virtual-keyboard-unstable-v1 when
         * the compositor supports it, otherwise via uinput.
         * @param diffPart pairs of deleted part and added part
         */
        void performReplacement(DiffPart diffPart, bool allowAppHook = true);

        /**
         * @brief Replaces the last character, either through surrounding text or through uinput.
         * @param diff pairs of deleted part and added part
         * @param logMsg Message to log once the replacement is issued.
         */
        void commitOrReplace(DiffPart diffPart, const std::string& logMsg);

        /**
         * @brief Forwards special keys (cursor move, Tab, Escape, modifiers) and reports
         * whether the event is consumed.
         * @param keyEvent The key event.
         * @param currentSym The current key symbol.
         * @return True when the event was forwarded.
         */
        bool forwardSpecialKey(KeyEvent& keyEvent, KeySym& currentSym);

        /**
         * @brief Reads the text the engine wants to commit.
         * @return The pending commit text, empty when there is none.
         */
        std::u32string pullCommitString();

        /**
         * @brief Reads the current engine preedit.
         * @return The preedit text, empty when there is none.
         */
        std::u32string pullPreeditString();

        /**
         * @brief Handles the double space to period replacement.
         */
        void handleDoubleSpaceReplacement();

        /**
         * @brief Handles the double hyphen to em-dash replacement.
         */
        void handleDoubleHyphenReplacement();

        /**
         * @brief Checks and forwards special keys.
         * @param keyEvent The key event.
         * @param currentSym Current key symbol (may be modified).
         * @return True if key was forwarded.
         */
        bool checkForwardSpecialKey(KeyEvent& keyEvent, KeySym& currentSym);

        /**
         * @brief Handles uinput mode processing.
         * @param keyEvent The key event.
         * @param currentSym Current key symbol.
         */
        void handleUinputMode(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Mirrors an edit this addon just made into fcitx's surrounding text cache.
         *
         * Clients refresh surrounding text asynchronously. Until that update arrives the cached
         * text is stale, so the next key would compute the wrong word and corrupt the field.
         * @param added Text inserted at the cursor.
         * @param deletedChars Code points deleted before the cursor.
         */
        void syncSurroundingEdit(std::u32string_view added, size_t deletedChars);

        /**
         * @brief Handles surrounding text mode.
         * @param keyEvent The key event.
         * @param currentSym Current key symbol.
         */
        void handleSurroundingText(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Handles Off mode with macro shadow processing.
         * @param keyEvent The key event.
         * @param currentSym Current key symbol.
         */
        void handleOffModeMacro(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Handles processing normal key events.
         * @param keyEvent The key event.
         * @param currentSym Current key symbol.
         */
        void processNormalKey(KeyEvent& keyEvent, KeySym currentSym);

        /**
         * @brief Appends text to the batch that goes out as a single commitString.
         * @param text Text to append.
         */
        void appendCommit(std::u32string_view text);

        /**
         * @brief Sends the batch as one commitString, immediately or through the deferred timer.
         */
        void flushCommitBatch();

        /**
         * @brief Flushes the batch immediately, merging any commit deferred for the event loop.
         */
        void flushCommitBatchNow();

        /**
         * @brief Arms the deferred commit timer when it is not armed yet.
         */
        void scheduleDeferredCommit();

        /**
         * @brief Queues the echo-driven key burst behind the D-Bus text commit.
         *
         * The pipeline runs outside the current key event so a commit batched into a
         * ProcessKeyEventBatch reply leaves before the barrier call.
         * @param count Number of backspaces to inject.
         */
        void scheduleEchoBurstAfterCommit(size_t count);

        /**
         * @brief Moves the pipeline forward after the text commit is on the bus.
         *
         * When the D-Bus module is available it sends a Ping barrier and waits for the
         * reply; the reply proves the bus routed the preceding CommitString. Without a
         * bus (headless tests, non-dbus frontend) the burst is injected directly.
         */
        void startDbusAckWait();

        /**
         * @brief Injects the queued echo burst after the D-Bus ack, or as a fallback.
         */
        void runPendingEchoBurst();

        /**
         * @brief Returns the settle delay before committing after the last echo.
         *
         * The observed echo gap estimates how long the client needs to receive the
         * injected keys. Adding one settle window keeps a 1 ms post-delay safe while
         * respecting larger configured delays.
         * @param configuredMs Configured post-delay in milliseconds.
         * @return Delay to use, clamped to the supported range.
         */
        [[nodiscard]] int adaptivePostDelayMs(int configuredMs) const;

        /**
         * @brief Returns the connection the input context is registered on.
         *
         * This is the connection that carries the context's CommitString signal,
         * which may be the portal bus rather than the module's main bus.
         * @return The registered bus, or null for non-D-Bus input contexts.
         */
        [[nodiscard]] dbus::Bus* dbusBus() const;

        /**
         * @brief Delivers text that is still waiting for the deferred timer, then the current batch.
         */
        void deliverPendingCommits();

        /// @brief Records whether a pressed key was queued or dropped while waiting for a replacement or commit.
        void bufferKey(KeyEntry entry, std::string_view phase);

        /**
         * @brief Replays keystrokes buffered during replacement.
         *
         * When g_isDeleting is true, non-special keystrokes are buffered
         * instead of being discarded. This method replays them after the
         * replacement completes.
         */
        void replayBufferedKeys();

        /**
         * @brief Checks if the key symbol matches the configured macro-skip modifier.
         * @param sym Key symbol to check.
         * @return True if the key is the configured trigger modifier (left/right same).
         */
        [[nodiscard]] bool isMacroSkipModifier(KeySym sym) const;

        /**
         * @brief Tracks a modifier tap (keydown then consecutive keyup) to skip macro.
         * @param keyEvent The modifier key event.
         */
        void handleModifierTap(const KeyEvent& keyEvent);

        /**
         * @brief Cancels an in-progress modifier tap when another key arrives.
         */
        void cancelModifierTap();

        /**
         * @brief Updates the live Shift press state from a Shift key event.
         *
         * fcitx5 exposes modifiers only per key event, so the addon keeps the
         * running press state itself to answer "is Shift held right now" at
         * replay time.
         * @param keyEvent The Shift_L/Shift_R press or release event.
         */
        void trackShiftModifier(const KeyEvent& keyEvent);

        /**
         * @brief Whether either Shift_L or Shift_R is currently held.
         * @return True while at least one Shift key is held.
         */
        [[nodiscard]] bool isShiftHeld() const noexcept {
            return shiftLeftHeld_ || shiftRightHeld_;
        }

        /**
         * @brief Forgets the tracked Shift state, e.g. after a focus-out may have swallowed a release.
         */
        void forgetShiftState();

        /**
         * @brief Re-enables macro when the current word ends (engine preedit empty).
         */
        void reEnableMacroAfterWordEnd();

        /**
         * @brief Clears the macro-skip state and re-syncs the engine.
         */
        void resetMacroSkip();
    };

} // namespace fcitx

#endif // _FCITX5_LOTUS_STATE_H_
