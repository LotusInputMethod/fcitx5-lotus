/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file common-i18n.cpp
 * @brief tinygettext dictionary management for the addon and the settings app.
 */

#include "common-i18n.h"

#include <fcitx-config/iniparser.h>
#include <fcitx-config/rawconfig.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <system_error>

#include <tinygettext/dictionary_manager.hpp>
#include <tinygettext/language.hpp>
#include <tinygettext/log.hpp>

namespace {
    std::mutex                            g_updateMutex;
    std::atomic<tinygettext::Dictionary*> g_dictionary{nullptr};

    tinygettext::DictionaryManager&       manager() {
        static std::unique_ptr<tinygettext::DictionaryManager> instance = [] {
            auto dictManager = std::make_unique<tinygettext::DictionaryManager>("UTF-8");
            tinygettext::Log::set_log_info_callback(nullptr); // no "Couldn't translate" spam
            std::error_code error;
            if (std::filesystem::is_directory(LOTUS_PO_INSTALL_DIR, error)) {
                dictManager->add_directory(LOTUS_PO_INSTALL_DIR);
            }
            error.clear();
            if (std::filesystem::is_directory(LOTUS_PO_SOURCE_DIR, error)) {
                dictManager->add_directory(LOTUS_PO_SOURCE_DIR);
            }
            return dictManager;
        }();
        return *instance;
    }
} // namespace

namespace lotus::i18n {

    void setLanguage(bool vietnamese) {
        const std::scoped_lock lock(g_updateMutex);
        auto&                  dictManager = manager();
        dictManager.set_language(tinygettext::Language::from_spec(vietnamese ? "vi" : "en"));
        g_dictionary.store(&dictManager.get_dictionary(), std::memory_order_release);
    }

    void configureFromAddonConfig() {
        fcitx::RawConfig raw;
        fcitx::readAsIni(raw, "conf/lotus.conf");
        const std::string* value   = raw.valueByPath("InterfaceLanguage");
        const bool         english = value != nullptr && (*value == "English" || *value == "0");
        setLanguage(!english); // missing key = Vietnamese (default option)
    }

    std::string translate(std::string_view msgid) {
        if (msgid.empty()) {
            return {};
        }
        tinygettext::Dictionary* dictionary = g_dictionary.load(std::memory_order_acquire);
        if (dictionary == nullptr) {
            return std::string(msgid);
        }
        return dictionary->translate(std::string(msgid));
    }

    const char* translateCStr(const char* msgid) {
        thread_local std::string buffer;
        buffer = translate(msgid == nullptr ? std::string_view{} : std::string_view(msgid));
        return buffer.c_str();
    }

} // namespace lotus::i18n
