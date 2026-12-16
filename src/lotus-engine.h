/*
 * SPDX-FileCopyrightText: 2022-2022 CSSlayer <wengxt@gmail.com>
 * SPDX-FileCopyrightText: 2025 Võ Ngô Hoàng Thành <thanhpy2009@gmail.com>
 * SPDX-FileCopyrightText: 2026 Nguyễn Hoàng Kỳ  <nhktmdzhg@gmail.com>
 * SPDX-FileCopyrightText: 2026 kimxuanhong <kimxuanhong@outlook.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

/**
 * @file lotus-engine.h
 * @brief Main engine implementation for fcitx5-lotus Vietnamese input method.
 */

#ifndef _FCITX5_LOTUS_ENGINE_H_
#define _FCITX5_LOTUS_ENGINE_H_

#include "lotus-config.h"
#include <functional>
#include <mutex>
#include <memory>
#include <vector>
#include <fcitx-config/iniparser.h>
#include <fcitx/action.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>
#include <fcitx-utils/event.h>
#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/keysym.h>
#include "common-export.h"
#include "lotus-kb-sender.h"
#include "apphook/lotus-apphook-server.h"

// Owned through shared/unique pointers, so the full types stay in the .cpp files.
namespace lotus {
    class Dictionary;
    class MacroTable;
}
class EmojiLoader;

namespace fcitx {

    class LotusState;
    class WindowFocusTracker;
    class LotusX11MouseWatcher;

    /**
     * @brief Builds the macro table of the engine from the macro table configuration.
     * @param macroTable Macro table read from the configuration file.
     * @return Shared macro table; empty when the configuration has no macro.
     */
    std::shared_ptr<const lotus::MacroTable> buildMacroTable(const lotusMacroTable& macroTable);

    /**
     * @brief Main engine class for Lotus input method.
     *
     * Handles input processing, configuration management, and UI actions.
     * Implements fcitx InputMethodEngine interface.
     */
    class LOTUS_EXPORT LotusEngine final : public InputMethodEngineV2 {
      public:
        /**
         * @brief Gets the fcitx instance.
         * @return Pointer to the fcitx instance.
         */
        Instance* instance() const {
            return &instance_;
        }

        /**
         * @brief Gets the keyboard request sender that owns the uinput keyboard socket.
         * @return Sender used by every burst.
         */
        KbSender& kbSender() {
            return kbSender_;
        }

        /**
         * @brief Whether a uinput server can currently receive keyboard requests.
         * @return True when the mouse watcher is connected or the keyboard socket is open.
         */
        [[nodiscard]] bool uinputServerAvailable() const;

        /**
         * @brief Returns the Lotus state of an input context.
         * @param ic Input context, may be null.
         * @return The state, or null when the context is gone.
         */
        LotusState* stateFor(InputContext* ic);

        /**
         * @brief Schedules a task on the fcitx event loop thread.
         *
         * Safe to call from the virtual keyboard worker thread.
         * @param task Task to run inside the event loop.
         */
        void scheduleOnMainThread(std::function<void()> task);

        /**
         * @brief Constructs the Lotus engine.
         * @param instance Pointer to fcitx instance.
         */
        explicit LotusEngine(Instance* instance);

        /**
         * @brief Destroys the engine and releases resources.
         */
        ~LotusEngine() override;

        // Rule of five
        LotusEngine(const LotusEngine&)            = delete;
        LotusEngine& operator=(const LotusEngine&) = delete;
        LotusEngine(LotusEngine&&)                 = delete;
        LotusEngine& operator=(LotusEngine&&)      = delete;

        /**
         * @brief Get the resolved rule (mode + delay overrides) for an application.
         * @param appName Application/program name.
         * @return The stored rule, or the global mode with zeroed delay overrides.
         */
        LotusAppRuleSetting getAppRuleSetting(const std::string& appName) const;

        /**
         * @brief Activates the input method for an input context.
         * @param entry Input method entry.
         * @param event Activation event.
         */
        void activate(const InputMethodEntry& entry, InputContextEvent& event) override;

        /**
         * @brief Deactivates the input method.
         * @param entry Input method entry.
         * @param event Deactivation event.
         */
        void deactivate(const InputMethodEntry& entry, InputContextEvent& event) override;

        /**
         * @brief Processes key events.
         * @param entry Input method entry.
         * @param keyEvent The key event to process.
         */
        void keyEvent(const InputMethodEntry& entry, KeyEvent& keyEvent) override;

        /**
         * @brief Resets the input method state.
         * @param entry Input method entry.
         * @param event Reset event.
         */
        void reset(const InputMethodEntry& entry, InputContextEvent& event) override;

        /**
         * @brief Reloads configuration from disk.
         */
        void reloadConfig() override;

        /**
         * @brief Gets the current configuration.
         * @return Pointer to configuration object.
         */
        const Configuration* getConfig() const override {
            return &config_;
        }

        /**
         * @brief Gets a sub-configuration by path.
         * @param path Sub-config path.
         * @return Pointer to sub-configuration.
         */
        const Configuration* getSubConfig(const std::string& path) const override;

        /**
         * @brief Applies configuration changes.
         * @param config New configuration.
         */
        void setConfig(const RawConfig& config) override;

        /**
         * @brief Applies sub-configuration changes.
         * @param path Sub-config path.
         * @param config New sub-configuration.
         */
        void setSubConfig(const std::string& path, const RawConfig& config) override;

        /**
         * @brief Gets the current sub-mode label.
         * @param entry Input method entry.
         * @param inputContext Current input context.
         * @return Mode label string.
         */
        std::string subMode(const InputMethodEntry& entry, InputContext& inputContext) override;

        /**
         * @brief Sets the current sub-mode icon.
         * @param entry Input method entry.
         * @param inputContext Current input context.
         * @return Icon name string.
         */
        std::string subModeIconImpl(const InputMethodEntry& entry, InputContext& inputContext) override;

        /**
         * @brief Sets the current sub-mode label.
         * @param entry Input method entry.
         * @param inputContext Current input context.
         * @return Label string.
         */
        std::string subModeLabelImpl(const InputMethodEntry& entry, InputContext& inputContext) override;

        /**
         * @brief Gets the current configuration.
         * @return Reference to lotus configuration.
         */
        const auto& config() const {
            return config_;
        }

        /**
         * @brief Gets the custom keymap configuration.
         * @return Reference to custom keymap.
         */
        const lotusCustomKeymap& customKeymap() const;

        /**
         * @brief Gets the dictionary shared with every input context.
         * @return Shared dictionary (null when no dictionary file was loaded).
         */
        const std::shared_ptr<const lotus::Dictionary>& dictionary() const;

        /**
         * @brief Gets the macro table shared with every input context.
         * @return Shared macro table.
         */
        const std::shared_ptr<const lotus::MacroTable>& macroTable() const;

        /**
         * @brief Gets the emoji loader.
         * @return Reference to emoji loader instance.
         */
        EmojiLoader& emojiLoader();

        /** @brief Whether a different input context currently owns focus. */
        bool otherContextActive(const InputContext* ic) const {
            return (activeContext_.get() != nullptr) && activeContext_.get() != ic;
        }

        /**
         * @brief Reports the PID of the focused application for injection.
         * @return Focused application process ID, or zero if unknown.
         */
        [[nodiscard]] pid_t appHookPid() const;
        /**
         * @brief Provides the application-hook loader owned by the Lotus engine.
         * @return Reference to the loader.
         */
        LotusAppHook& appHook() {
            return appHook_;
        }

      private:
        Instance&                                            instance_;
        lotusConfig                                          config_;
        lotusCustomKeymap                                    customKeymap_;
        lotusCustomKeymap                                    emptyCustomKeymap_;

        lotusMacroTable                                      macroTables_;
        std::shared_ptr<const lotus::MacroTable>             macroTable_;
        lotusAppRules                                        appRulesTables_;

        KbSender                                             kbSender_;
        FactoryFor<LotusState>                               factory_;

        std::unique_ptr<SimpleAction>                        charsetAction_;
        std::vector<std::unique_ptr<SimpleAction>>           charsetSubAction_;
        std::unique_ptr<Menu>                                charsetMenu_;

        std::unique_ptr<SimpleAction>                        spellCheckAction_;
        std::unique_ptr<SimpleAction>                        macroAction_;
        std::unique_ptr<SimpleAction>                        capitalizeMacroAction_;
        std::unique_ptr<SimpleAction>                        autoNonVnRestoreAction_;
        std::unique_ptr<SimpleAction>                        enableDictionaryAction_;
        std::unique_ptr<SimpleAction>                        settingsAction_;
        std::vector<SimpleAction*>                           toggleActions_;
        std::vector<ScopedConnection>                        connections_;
        std::shared_ptr<const lotus::Dictionary>             dictionary_;
        std::unordered_map<std::string, LotusAppRuleSetting> appRules_;
        std::string                                          appRulesPath_;
        bool                                                 isSelectingAppMode_ = false;
        std::string                                          currentConfigureApp_;
        std::unique_ptr<EventSourceTime>                     cycleModeNotificationTimer_;
        static constexpr uint64_t                            kCycleModeNotificationTimeoutUsec = 800000; // 800ms in microseconds
        FCITX_ADDON_DEPENDENCY_LOADER(emoji, instance_.addonManager());
        std::unique_ptr<EmojiLoader>           emojiLoader_;
        std::unique_ptr<WindowFocusTracker>    windowFocusTracker_;
        LotusAppHook                           appHook_;
        EventDispatcher                        appRuleDispatcher_;
        TrackableObjectReference<InputContext> activeContext_;
        std::string                            activeProgram_;
        bool                                   isGnome_ = false;
        mutable std::mutex                     appRulesMutex_;
        std::unordered_map<KeySym, LotusMode>  modeMenuMapping_;
        std::unique_ptr<EventSourceIO>         mouseEventSource_;
        std::unique_ptr<LotusX11MouseWatcher>  x11MouseWatcher_;

        /**
         * @brief (Re)loads the custom dictionary from disk into the Go engine handle.
         */
        void loadDictionary();

        /**
         * @brief Refreshes the bamboo engine with current settings.
         */
        void refreshEngine();

        /**
         * @brief Refreshes engine options from configuration.
         */
        void refreshOption();

        /**
         * @brief Saves current configuration to disk.
         */
        void saveConfig() {
            safeSaveAsIni(config_, "conf/lotus.conf");
        }

        /**
         * @brief Initialize toggle action
         * @param action The action to initialize
         * @param option The option to toggle
         * @param actionId The action ID
         * @param iconName The icon name
         * @param textLong The long text
         * @param textOnOff The text to display when on/off
         * @param uiManager The UI manager
         * 
        */
        void initToggleAction(std::unique_ptr<SimpleAction>& action, Option<bool>& option, const std::string& actionId, const std::string& iconName, const std::string& textLong,
                              const std::string& textOnOff, UserInterfaceManager& uiManager);

        /**
         * @brief Update toggle action
         * @param ic The input context
         * @param action The action to update
         * @param option The option to toggle
         * @param textOnOff The text to display when on/off
         */
        static void updateAction(InputContext* ic, SimpleAction& action, Option<bool>& option, const std::string& textOnOff);

        /**
         * @brief Updates the charset action UI.
         * @param ic Current input context.
         */
        void updateCharsetAction(InputContext* ic);

        /**
         * @brief Populates input method names from bamboo core.
         */
        void populateConfig();

        /**
         * @brief Loads application-specific mode rules.
         */
        void loadAppRules();

        /**
         * @brief Saves application-specific mode rules.
         */
        void saveAppRules() const;

        /**
         * @brief Get application-specific mode rules
         * @return Current application-specific mode rules
        */

        LotusMode getAppRule(const std::string& appName) const;

        /**
         * @brief Set application-specific mode rules
         * @param appName The application name
         * @param mode The mode to set
         */
        void setAppRule(const std::string& appName, LotusMode mode);

        /**
         * @brief Handles the key event while the application mode menu is open.
         * @param keyEvent The key event.
         * @return True when the event was consumed by the menu.
         */
        bool handleAppModeMenu(KeyEvent& keyEvent);

        /**
         * @brief Handles the cycle mode hotkey.
         * @param ic Current input context.
         * @param keyEvent The key event.
         * @return True when the event was consumed by the hotkey.
         */
        bool handleCycleModeHotkey(InputContext* ic, KeyEvent& keyEvent);

        /**
         * @brief Handles the mode menu hotkey.
         * @param ic Current input context.
         * @param keyEvent The key event.
         * @return True when the event was consumed by the hotkey.
         */
        bool handleModeMenuHotkey(InputContext* ic, KeyEvent& keyEvent);

        /**
         * @brief Collects the visible modes in Mode Order order, skipping duplicates.
         * @return The enabled modes in the order they are cycled through.
         */
        std::vector<LotusMode> enabledModesInOrder() const;

        /**
         * @brief Shows the application mode selection menu.
         * @param ic Current input context.
         */
        void showAppModeMenu(InputContext* ic);

        /**
         * @brief Shows a brief notification of the cycled mode.
         * @param mode The mode that was cycled to.
         * @param ic Current input context.
         */
        void showCycleModeNotification(LotusMode mode, InputContext* ic);

        /**
         * @brief Closes the application mode selection menu.
         */
        void closeAppModeMenu();

        /**
         * @brief Sets the current input mode.
         * @param mode The mode to set.
         * @param ic Current input context.
         */
        void setMode(LotusMode mode, InputContext* ic);

        /**
         * @brief Warns through the desktop when a uinput mode is selected but the server is down.
         * @param mode Mode that was just selected.
         */
        void checkServerForMode(LotusMode mode);

        /**
         * @brief Resolves the app-rule name of an input context, caching it per input context.
         * @param ic Input context to resolve.
         * @return Application name, or a stable "ctx_<address>" key when nothing usable is known.
         */
        std::string programNameFor(InputContext* ic);

        /**
         * @brief Reapplies a shared input context's rule when accessibility identifies its application.
         */
        void refreshFocusedAppRule();

        /**
         * @brief Detects if the system is in dark mode.
         * @return true if dark mode, false if light mode or detection failed.
         */
        static bool isDarkMode();

        /**
         * @brief Removes any per-app rule for appName so the app follows the
         *        global Mode again.
         * @param appName Name of application.
         */
        void clearAppRule(const std::string& appName);

        /**
         * @brief Whether the selected injection backend still needs the uinput server.
         * @return False when the wlroots virtual keyboard or Xtest will deliver replacements.
         */
        [[nodiscard]] bool needsUinputServer() const;

        /**
         * @brief Starts or stops the mouse watcher to match the current backend.
         */
        void syncMouseWatcher();

        /**
         * @brief Closes the mouse socket and drops the watcher event source.
         */
        void teardownMouseWatcher();

        /**
         * @brief Connects and sets up IO watcher on Fcitx EventLoop for mouse click events.
         */
        void setupMouseWatcher();

        /**
         * @brief Handles a raw XInput2 button press for the focused context.
         */
        void handleX11MouseClick();

        /**
         * @brief Stops the XInput2 mouse watcher.
         */
        void teardownX11MouseWatcher();
    };

} // namespace fcitx

#endif // _FCITX5_LOTUS_ENGINE_H_
